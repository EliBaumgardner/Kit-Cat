#include "Analysis/SliceAnalysis.h"

#include "Analysis/LowPassFilter.h"

#include <flucoma/algorithms/public/DCT.hpp>
#include <flucoma/algorithms/public/MelBands.hpp>
#include <flucoma/algorithms/public/OnsetSegmentation.hpp>
#include <flucoma/algorithms/public/STFT.hpp>
#include <flucoma/algorithms/public/YINFFT.hpp>
#include <flucoma/data/FluidMemory.hpp>
#include <flucoma/data/TensorTypes.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

SliceAnalysis::Result SliceAnalysis::analyse(const juce::File& file, const std::function<bool()>& shouldStop) const
{
    Result result;

    result.error = settingsError();

    if (result.error.isNotEmpty()) {
        return result;
    }

    readMonoSamples(file, result, shouldStop);

    if (result.error.isNotEmpty()) {
        return result;
    }

    return analyseSamples(std::move(result.samples), shouldStop);
}

SliceAnalysis::Result SliceAnalysis::analyseSamples(std::vector<float> samples, const std::function<bool()>& shouldStop) const
{
    Result result;

    result.lengthInSamples = static_cast<juce::int64>(samples.size());
    result.samples         = std::move(samples);
    result.error           = settingsError();

    if (result.error.isNotEmpty() || result.samples.empty()) {
        return result;
    }

    const Frames frames = analyseFrames(result.samples, shouldStop);

    if (shouldStop()) {
        result.error = stoppedError;
        return result;
    }

    collectSlices(frames, result);

    return result;
}

void SliceAnalysis::readMonoSamples(const juce::File& file, Result& result, const std::function<bool()>& shouldStop, juce::int64 expectedLength) const
{
    juce::AudioFormatManager formats;

    juce::LagrangeInterpolator interpolator;

    formats.registerBasicFormats();

    const std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));

    if (reader == nullptr || reader->numChannels == 0) {
        result.error = "Could not read " + file.getFullPathName();
        return;
    }

    if (! (reader->sampleRate >= minimumSourceRate && reader->sampleRate <= maximumSourceRate)) {
        result.error = file.getFileName() + " has a sample rate Kit-Cat cannot read (" + juce::String(reader->sampleRate) + " Hz)";
        return;
    }

    const double speedRatio = reader->sampleRate / sampleRate;

    const juce::int64 sourceLength    = std::max(static_cast<juce::int64>(0), reader->lengthInSamples);
    const double      resampledDouble = std::ceil(static_cast<double>(sourceLength) / speedRatio);

    if (sourceLength > std::numeric_limits<int>::max() || resampledDouble > static_cast<double>(std::numeric_limits<int>::max())) {
        result.error = file.getFileName() + " is too long to analyse";
        return;
    }

    const int resampledLength = static_cast<int>(resampledDouble);

    if (expectedLength != anyLength && resampledLength != expectedLength) {
        result.error = changedError(file);
        return;
    }

    const int channelCount = static_cast<int>(reader->numChannels);

    std::vector<float> mono(static_cast<size_t>(sourceLength), 0.0f);

    juce::AudioBuffer<float> block(channelCount, readBlockSize);

    for (juce::int64 start = 0; start < sourceLength; start += readBlockSize) {
        const int count = static_cast<int>(std::min(static_cast<juce::int64>(readBlockSize), sourceLength - start));

        if (shouldStop()) {
            result.error = stoppedError;
            return;
        }

        reader->read(&block, 0, count, start, true, true);

        for (int channel = 0; channel < channelCount; ++channel) {
            juce::FloatVectorOperations::add(mono.data() + start, block.getReadPointer(channel), count);
        }
    }

    juce::FloatVectorOperations::multiply(mono.data(), 1.0f / static_cast<float>(channelCount), static_cast<int>(sourceLength));

    // Low-pass forward and then backward before lowering the rate, so nothing folds back and no onset moves.
    if (speedRatio > 1.0) {
        LowPassFilter filter;

        filter.prepare(reader->sampleRate, antiAliasCutoffRatio * sampleRate);

        for (float& sample : mono) {
            sample = filter.processSample(sample);
        }

        filter.reset();

        for (auto sample = mono.rbegin(); sample != mono.rend(); ++sample) {
            *sample = filter.processSample(*sample);
        }
    }

    result.lengthInSamples = resampledLength;
    result.samples.assign(static_cast<size_t>(resampledLength), 0.0f);

    interpolator.process(speedRatio, mono.data(), result.samples.data(), resampledLength, static_cast<int>(sourceLength), 0);
}

juce::String SliceAnalysis::settingsError() const
{
    const auto outside = [](double value, double lowest, double highest) { return ! (value >= lowest && value <= highest); };

    const int metric = static_cast<int>(onsetMetric);
    const int mode   = static_cast<int>(slicingMode);

    if (outside(threshold, 0.0, 1000.0)) {
        return "The onset threshold must be between 0 and 1000";
    }

    if (metric < 0 || metric >= onsetMetricCount) {
        return "The onset metric must be one of the " + juce::String(onsetMetricCount) + " listed";
    }

    if (mode != static_cast<int>(SlicingMode::Onset) && mode != static_cast<int>(SlicingMode::Granular)) {
        return "The slicing mode must be Onset or Granular";
    }

    if (minimumSliceFrames < 1 || outside(grainSizeMilliseconds, 1.0, 60000.0) || outside(grainHopMilliseconds, 1.0, 60000.0)) {
        return "The shortest slice and grain size and hop must be at least 1";
    }

    if (coefficientCount < minimumCoefficientCount || coefficientCount > std::min(maximumCoefficientCount, bandCount)) {
        return "The MFCC coefficient count must be between " + juce::String(minimumCoefficientCount) + " and " + juce::String(maximumCoefficientCount);
    }

    if (windowSize < 2 || hopSize < 1 || fftSize < windowSize || filterSize < 1 || filterSize > maximumFilterSize || outside(minimumFrequency, 1.0, maximumFrequency)) {
        return "The analysis frame settings are out of range";
    }

    return {};
}

juce::String SliceAnalysis::changedError(const juce::File& file)
{
    return file.getFileName() + " has changed since the analysis was saved";
}

SliceAnalysis::Frames SliceAnalysis::analyseFrames(const std::vector<float>& samples, const std::function<bool()>& shouldStop) const
{
    const fluid::index sampleCount = static_cast<fluid::index>(samples.size());
    const fluid::index binCount    = fftSize / 2 + 1;
    const fluid::index frameCount  = (sampleCount + hopSize) / hopSize;
    const fluid::index metric      = static_cast<fluid::index>(onsetMetric);

    fluid::RealVector padded(sampleCount + windowSize + hopSize);
    fluid::RealVector magnitude(binCount);
    fluid::RealVector mels(bandCount);
    fluid::RealVector coefficients(coefficientCount);
    fluid::RealVector yinOutput(2);

    fluid::ComplexVector spectrum(binCount);

    fluid::algorithm::STFT stft(windowSize, fftSize, hopSize);

    fluid::algorithm::MelBands bands(bandCount, fftSize);

    fluid::algorithm::DCT dct(bandCount, coefficientCount);

    fluid::algorithm::OnsetSegmentation onsets(fftSize, maximumFilterSize);

    fluid::algorithm::YINFFT yin(binCount);

    Frames frames;

    std::fill(padded.begin(), padded.end(), 0.0);
    std::copy(samples.begin(), samples.end(), padded.begin() + windowSize / 2);

    frames.mfccs.reserve(static_cast<size_t>(frameCount * coefficientCount));
    frames.pitches.reserve(static_cast<size_t>(frameCount));
    frames.confidences.reserve(static_cast<size_t>(frameCount));

    bands.init(minimumFrequency, maximumFrequency, bandCount, binCount, sampleRate, windowSize);
    dct.init(bandCount, coefficientCount);
    onsets.init(windowSize, fftSize, filterSize);

    for (fluid::index frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
        fluid::RealVectorView window = padded(fluid::Slice(frameIndex * hopSize, windowSize));

        if (shouldStop()) {
            return frames;
        }

        stft.processFrame(window, spectrum);
        fluid::algorithm::STFT::magnitude(spectrum, magnitude);
        bands.processFrame(magnitude, mels, false, false, true, fluid::FluidDefaultAllocator());
        dct.processFrame(mels, coefficients);
        yin.processFrame(magnitude, yinOutput, minimumFrequency, maximumFrequency, sampleRate, fluid::FluidDefaultAllocator());

        frames.mfccs.insert(frames.mfccs.end(), coefficients.begin(), coefficients.end());
        frames.pitches.push_back(yinOutput(0));
        frames.confidences.push_back(yinOutput(1));

        if (slicingMode == SlicingMode::Onset && onsets.processFrame(window, metric, filterSize, threshold, minimumSliceFrames, 0) > 0.0) {
            frames.onsetSamples.push_back(frameIndex * hopSize);
        }
    }

    return frames;
}

SliceAnalysis::Spans SliceAnalysis::findSpans(const Frames& frames, juce::int64 lengthInSamples) const
{
    Spans spans;

    if (slicingMode == SlicingMode::Granular) {
        const juce::int64 grainLengthSamples = std::max(static_cast<juce::int64>(1), static_cast<juce::int64>(grainSizeMilliseconds * sampleRate / 1000.0));
        const juce::int64 grainHopSamples    = std::max(static_cast<juce::int64>(1), static_cast<juce::int64>(grainHopMilliseconds * sampleRate / 1000.0));

        for (juce::int64 start = 0; start + grainLengthSamples <= lengthInSamples; start += grainHopSamples) {
            spans.emplace_back(start, start + grainLengthSamples);
        }

        return spans;
    }

    juce::int64 sliceStart = 0;

    for (const juce::int64 onset : frames.onsetSamples) {
        if (onset > sliceStart && onset < lengthInSamples) {
            spans.emplace_back(sliceStart, onset);
            sliceStart = onset;
        }
    }

    spans.emplace_back(sliceStart, lengthInSamples);

    return spans;
}

void SliceAnalysis::collectSlices(const Frames& frames, Result& result) const
{
    const juce::int64 frameTotal = static_cast<juce::int64>(frames.pitches.size());

    const size_t mfccWidth = static_cast<size_t>(coefficientCount);

    if (result.lengthInSamples == 0 || frameTotal == 0) {
        return;
    }

    const Spans spans = findSpans(frames, result.lengthInSamples);

    result.slices.reserve(spans.size());

    for (const juce::Range<juce::int64>& span : spans) {
        const juce::int64 firstFrame = std::min(span.getStart() / hopSize, frameTotal - 1);
        const juce::int64 endFrame   = std::clamp(span.getEnd() / hopSize, firstFrame + 1, frameTotal);

        const double frameCount    = static_cast<double>(endFrame - firstFrame);
        double       pitchSum      = 0.0;
        double       confidenceSum = 0.0;
        double       voicedWeight  = 0.0;

        Slice slice;

        slice.startSample = span.getStart();
        slice.endSample   = span.getEnd();
        slice.meanMfcc.assign(mfccWidth, 0.0);

        for (juce::int64 frame = firstFrame; frame < endFrame; ++frame) {
            const size_t frameIndex = static_cast<size_t>(frame);

            const double pitch      = frames.pitches[frameIndex];
            const double confidence = frames.confidences[frameIndex];

            confidenceSum += confidence;

            if (confidence > voicedConfidence && pitch > 0.0) {
                pitchSum     += pitch * confidence;
                voicedWeight += confidence;
            }

            for (size_t coefficient = 0; coefficient < mfccWidth; ++coefficient) {
                slice.meanMfcc[coefficient] += frames.mfccs[frameIndex * mfccWidth + coefficient];
            }
        }

        for (double& coefficient : slice.meanMfcc) {
            coefficient /= frameCount;
        }

        slice.pitchConfidence = confidenceSum / frameCount;

        if (voicedWeight > 0.0) {
            slice.pitch = pitchSum / voicedWeight;
        }

        result.slices.push_back(std::move(slice));
    }
}
