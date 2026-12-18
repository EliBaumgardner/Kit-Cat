#include "Processor/Corpus/Analysis/SliceAnalysis.h"

#include "Processor/Corpus/Analysis/FrameAnalyser.h"
#include "Processor/Corpus/Analysis/LowPassFilter.h"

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

    formats.registerBasicFormats();

    const std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));

    result.error = readerError(file, reader.get());

    if (result.error.isNotEmpty()) {
        return;
    }

    const double      speedRatio      = reader->sampleRate / sampleRate;
    const juce::int64 sourceLength    = std::max(static_cast<juce::int64>(0), reader->lengthInSamples);
    const double      resampledDouble = std::ceil(static_cast<double>(sourceLength) / speedRatio);

    result.error = lengthError(file, sourceLength, resampledDouble, expectedLength);

    if (result.error.isNotEmpty()) {
        return;
    }

    std::vector<float> mono = mixToMono(*reader, sourceLength, shouldStop);

    if (shouldStop()) {
        result.error = stoppedError;
        return;
    }

    lowerRate(mono, reader->sampleRate, result);
}

juce::String SliceAnalysis::settingsError() const
{
    const auto outside = [](double value, double lowest, double highest) { return ! (value >= lowest && value <= highest); };

    const int metric = static_cast<int>(onsetMetric);
    const int mode   = static_cast<int>(slicingMode);

    if (outside(threshold, 0.0, maximumThreshold)) {
        return "The onset threshold must be between 0 and " + juce::String(maximumThreshold);
    }

    if (metric < 0 || metric >= onsetMetricCount) {
        return "The onset metric must be one of the " + juce::String(onsetMetricCount) + " listed";
    }

    if (mode != static_cast<int>(SlicingMode::Onset) && mode != static_cast<int>(SlicingMode::Granular)) {
        return "The slicing mode must be Onset or Granular";
    }

    if (minimumSliceFrames < 1 || outside(grainSizeMilliseconds, 1.0, maximumGrainMilliseconds) || outside(grainHopMilliseconds, 1.0, maximumGrainMilliseconds)) {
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

void SliceAnalysis::collectSlices(const Frames& frames, Result& result) const
{
    if (result.lengthInSamples == 0 || frames.pitches.empty()) {
        return;
    }

    const Spans spans = findSpans(frames, result.lengthInSamples);

    result.slices.reserve(spans.size());

    for (const juce::Range<juce::int64>& span : spans) {
        result.slices.push_back(describeSpan(frames, span));
    }
}

SliceAnalysis::Frames SliceAnalysis::analyseFrames(const std::vector<float>& samples, const std::function<bool()>& shouldStop) const
{
    const fluid::index sampleCount = static_cast<fluid::index>(samples.size());
    const fluid::index frameCount  = (sampleCount + hopSize) / hopSize;

    fluid::RealVector padded(sampleCount + windowSize + hopSize);

    FrameAnalyser frameAnalyser(*this);

    Frames frames;

    std::fill(padded.begin(), padded.end(), 0.0);
    std::copy(samples.begin(), samples.end(), padded.begin() + windowSize / 2);

    frames.mfccs.reserve(static_cast<size_t>(frameCount * coefficientCount));
    frames.pitches.reserve(static_cast<size_t>(frameCount));
    frames.confidences.reserve(static_cast<size_t>(frameCount));

    for (fluid::index frameIndex = 0; frameIndex < frameCount && ! shouldStop(); ++frameIndex) {
        fluid::RealVectorView window = padded(fluid::Slice(frameIndex * hopSize, windowSize));

        frameAnalyser.analyse(window, frameIndex, frames);
    }

    return frames;
}

SliceAnalysis::Spans SliceAnalysis::findSpans(const Frames& frames, juce::int64 lengthInSamples) const
{
    Spans spans;

    if (slicingMode == SlicingMode::Granular) {
        const juce::int64 grainLength = static_cast<juce::int64>(grainSizeMilliseconds * sampleRate / millisecondsPerSecond);
        const juce::int64 grainHop    = static_cast<juce::int64>(grainHopMilliseconds * sampleRate / millisecondsPerSecond);

        const juce::int64 grainLengthSamples = std::max(static_cast<juce::int64>(1), grainLength);
        const juce::int64 grainHopSamples    = std::max(static_cast<juce::int64>(1), grainHop);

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

SliceAnalysis::Slice SliceAnalysis::describeSpan(const Frames& frames, juce::Range<juce::int64> span) const
{
    const juce::int64 frameTotal = static_cast<juce::int64>(frames.pitches.size());
    const juce::int64 firstFrame = std::min(span.getStart() / hopSize, frameTotal - 1);
    const juce::int64 endFrame   = std::clamp(span.getEnd() / hopSize, firstFrame + 1, frameTotal);

    const size_t mfccWidth  = static_cast<size_t>(coefficientCount);
    const double frameCount = static_cast<double>(endFrame - firstFrame);

    Slice slice { span.getStart(), span.getEnd(), 0.0, 0.0, std::vector<double>(mfccWidth, 0.0) };

    for (juce::int64 frame = firstFrame; frame < endFrame; ++frame) {
        const size_t frameIndex = static_cast<size_t>(frame);

        for (size_t coefficient = 0; coefficient < mfccWidth; ++coefficient) {
            slice.meanMfcc[coefficient] += frames.mfccs[frameIndex * mfccWidth + coefficient];
        }
    }

    for (double& coefficient : slice.meanMfcc) {
        coefficient /= frameCount;
    }

    measurePitch(frames, { firstFrame, endFrame }, slice);

    return slice;
}

std::vector<float> SliceAnalysis::mixToMono(juce::AudioFormatReader& reader, juce::int64 sourceLength, const std::function<bool()>& shouldStop) const
{
    const int channelCount = static_cast<int>(reader.numChannels);

    std::vector<float> mono(static_cast<size_t>(sourceLength), 0.0f);

    juce::AudioBuffer<float> block(channelCount, readBlockSize);

    for (juce::int64 start = 0; start < sourceLength && ! shouldStop(); start += readBlockSize) {
        const int count = static_cast<int>(std::min(static_cast<juce::int64>(readBlockSize), sourceLength - start));

        reader.read(&block, 0, count, start, true, true);

        for (int channel = 0; channel < channelCount; ++channel) {
            juce::FloatVectorOperations::add(mono.data() + start, block.getReadPointer(channel), count);
        }
    }

    juce::FloatVectorOperations::multiply(mono.data(), 1.0f / static_cast<float>(channelCount), static_cast<int>(sourceLength));

    return mono;
}

juce::String SliceAnalysis::readerError(const juce::File& file, const juce::AudioFormatReader* reader)
{
    if (reader == nullptr || reader->numChannels == 0) {
        return "Could not read " + file.getFullPathName();
    }

    const juce::String rate = juce::String(reader->sampleRate);

    if (! (reader->sampleRate >= minimumSourceRate && reader->sampleRate <= maximumSourceRate)) {
        return file.getFileName() + " has a sample rate Kit-Cat cannot read (" + rate + " Hz)";
    }

    return {};
}

juce::String SliceAnalysis::lengthError(const juce::File& file, juce::int64 sourceLength, double resampledLength, juce::int64 expectedLength)
{
    const double longest = static_cast<double>(std::numeric_limits<int>::max());

    if (sourceLength > std::numeric_limits<int>::max() || resampledLength > longest) {
        return file.getFileName() + " is too long to analyse";
    }

    if (expectedLength != anyLength && static_cast<juce::int64>(resampledLength) != expectedLength) {
        return file.getFileName() + changedSuffix;
    }

    return {};
}

void SliceAnalysis::measurePitch(const Frames& frames, juce::Range<juce::int64> frameRange, Slice& slice)
{
    const double frameCount = static_cast<double>(frameRange.getLength());

    double pitchSum      = 0.0;
    double confidenceSum = 0.0;
    double voicedWeight  = 0.0;

    for (juce::int64 frame = frameRange.getStart(); frame < frameRange.getEnd(); ++frame) {
        const double pitch      = frames.pitches[static_cast<size_t>(frame)];
        const double confidence = frames.confidences[static_cast<size_t>(frame)];

        confidenceSum += confidence;

        if (confidence > voicedConfidence && pitch > 0.0) {
            pitchSum     += pitch * confidence;
            voicedWeight += confidence;
        }
    }

    slice.pitchConfidence = confidenceSum / frameCount;

    if (voicedWeight > 0.0) {
        slice.pitch = pitchSum / voicedWeight;
    }
}

void SliceAnalysis::lowerRate(std::vector<float>& mono, double sourceRate, Result& result)
{
    const double speedRatio   = sourceRate / sampleRate;
    const int    sourceLength = static_cast<int>(mono.size());

    juce::LagrangeInterpolator interpolator;

    if (speedRatio > 1.0) {
        filterBothWays(mono, sourceRate);
    }

    result.lengthInSamples = static_cast<int>(std::ceil(static_cast<double>(sourceLength) / speedRatio));
    result.samples.assign(static_cast<size_t>(result.lengthInSamples), 0.0f);

    interpolator.process(speedRatio, mono.data(), result.samples.data(), result.lengthInSamples, sourceLength, 0);
}

void SliceAnalysis::filterBothWays(std::vector<float>& samples, double sourceRate)
{
    LowPassFilter filter;

    filter.prepare(sourceRate, antiAliasCutoffRatio * sampleRate);

    for (float& sample : samples) {
        sample = filter.processSample(sample);
    }

    filter.reset();

    for (auto sample = samples.rbegin(); sample != samples.rend(); ++sample) {
        *sample = filter.processSample(*sample);
    }
}
