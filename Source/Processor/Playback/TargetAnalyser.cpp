module;

#include "Libraries/JuceMacros.h"
#include <flucoma/algorithms/public/DCT.hpp>
#include <flucoma/algorithms/public/MelBands.hpp>
#include <flucoma/algorithms/public/STFT.hpp>
#include <flucoma/algorithms/util/FFT.hpp>
#include <flucoma/data/FluidMemory.hpp>
#include <flucoma/data/TensorTypes.hpp>

module KitCat.Processor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

TargetAnalyser::TargetAnalyser()
    : inputBuffer (defaultWindowSize),
      magnitude   (defaultBinCount),
      mels        (defaultBandCount),
      coefficients(defaultCoefficientCount),
      spectrum    (defaultBinCount),
      stft        (defaultWindowSize, defaultWindowSize, defaultHopSize),
      bands       (defaultBandCount, defaultWindowSize),
      dct         (defaultBandCount, maximumCoefficients),
      pitchFFT    (defaultWindowSize)
{
    prepare({});
}

void TargetAnalyser::prepare(const Settings& settings)
{
    jassert(settings.sampleRate > 0.0 && juce::isPowerOfTwo(settings.windowSize) && settings.windowSize >= minimumWindowSize && settings.windowSize <= maximumWindowSize);
    jassert(settings.hopSize >= 1 && settings.hopSize <= settings.windowSize && settings.bandCount >= 2 && settings.bandCount <= maximumBandCount);
    jassert(settings.coefficientCount >= 2 && settings.coefficientCount <= std::min(settings.bandCount, maximumCoefficients));

    sampleRate = SliceAnalysis::sampleRate;

    if (settings.sampleRate > 0.0) {
        sampleRate = settings.sampleRate;
    }

    windowSize       = juce::nextPowerOfTwo(std::clamp(settings.windowSize, minimumWindowSize, maximumWindowSize));
    fftSize          = windowSize;
    hopSize          = std::clamp(settings.hopSize, 1, windowSize);
    bandCount        = std::clamp(settings.bandCount, 2, maximumBandCount);
    coefficientCount = std::clamp(settings.coefficientCount, 2, std::min(bandCount, maximumCoefficients));
    binCount         = fftSize / 2 + 1;

    inputBuffer.resize(windowSize);
    spectrum.resize(binCount);
    magnitude.resize(binCount);
    mels.resize(bandCount);
    coefficients.resize(coefficientCount);
    squareMagnitude.resize(binCount);
    mirroredSquareMagnitude.resize(2 * (binCount - 1));
    difference.resize(binCount);

    pitchFFT.resize(2 * (binCount - 1));
    stft.resize(windowSize, fftSize, hopSize);

    bands.init(minimumFrequency, maximumFrequency, bandCount, binCount, sampleRate, windowSize);
    dct.init(bandCount, coefficientCount);
}

TargetAnalyser::TargetFeatures TargetAnalyser::processFrame(const float* windowSamples, int sampleCount) noexcept
{
    TargetFeatures features;

    features.coefficientCount = coefficientCount;
    features.rms              = readWindow(windowSamples, sampleCount);

    if (features.rms < silenceLevel) {
        return features;
    }

    stft.processFrame(inputBuffer, spectrum);
    fluid::algorithm::STFT::magnitude(spectrum, magnitude);
    bands.processFrame(magnitude, mels, false, false, true, fluid::FluidDefaultAllocator());
    dct.processFrame(mels, coefficients);

    for (int coeff = 0; coeff < coefficientCount && coeff < maximumCoefficients; ++coeff) {
        features.mfccs[static_cast<std::size_t>(coeff)] = coefficients(coeff);
    }

    detectPitch(features);

    return features;
}

void TargetAnalyser::detectPitch(TargetFeatures& features)
{
    fluid::index minimumLag = std::lrint(sampleRate / maximumFrequency);
    fluid::index maximumLag = std::lrint(sampleRate / minimumFrequency);

    const double runningSum = differenceFunction();

    minimumLag = std::min(minimumLag, binCount - 1);
    maximumLag = std::min(maximumLag, binCount - minimumLag - 1);

    if (runningSum <= 0.0 || maximumLag <= minimumLag) {
        return;
    }

    const PitchPeak peak = findPeak(minimumLag, maximumLag);

    if (peak.lag < 0.0) {
        return;
    }

    const double pitch = sampleRate / (static_cast<double>(minimumLag) + peak.lag);

    features.pitchConfidence = std::max(1.0 + peak.value, 0.0);

    if (pitch > minimumFrequency) {
        const double frequencyRatio = pitch / SliceAnalysis::referenceFrequency;

        features.pitchNote = SliceAnalysis::referenceNote + SliceAnalysis::semitonesPerOctave * std::log2(frequencyRatio);
    }
}

float TargetAnalyser::readWindow(const float* windowSamples, int sampleCount) noexcept
{
    const int count = std::min(sampleCount, windowSize);

    double sumSquares = 0.0;

    for (int sample = 0; sample < count; ++sample) {
        const double value = static_cast<double>(windowSamples[sample]);

        inputBuffer(sample) = value;
        sumSquares         += value * value;
    }

    for (int sample = count; sample < windowSize; ++sample) {
        inputBuffer(sample) = 0.0;
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(windowSize)));
}

double TargetAnalyser::differenceFunction() noexcept
{
    double squareSum  = 0.0;
    double runningSum = 0.0;

    for (fluid::index bin = 0; bin < binCount; ++bin) {
        squareMagnitude(bin) = magnitude(bin) * magnitude(bin);
    }

    squareSum = 2.0 * squareMagnitude.sum();

    for (fluid::index bin = 0; bin < binCount; ++bin) {
        mirroredSquareMagnitude(bin) = squareMagnitude(bin);
    }

    for (fluid::index bin = 0; bin < binCount - 2; ++bin) {
        mirroredSquareMagnitude(binCount + bin) = squareMagnitude(binCount - 2 - bin);
    }

    const Eigen::Map<Eigen::ArrayXcd> transform = pitchFFT.process(mirroredSquareMagnitude);

    difference    = squareSum - transform.real();
    difference(0) = 1.0;

    for (fluid::index lag = 1; lag < binCount; ++lag) {
        runningSum      += difference(lag);
        difference(lag) *= lag / runningSum;
    }

    return runningSum;
}

TargetAnalyser::PitchPeak TargetAnalyser::findPeak(fluid::index minimumLag, fluid::index maximumLag) const noexcept
{
    PitchPeak peak;

    double floor = std::numeric_limits<double>::max();

    for (fluid::index lag = minimumLag; lag < maximumLag; ++lag) {
        floor = std::min(floor, -difference(lag));
    }

    for (fluid::index lag = minimumLag + 1; lag < maximumLag - 1; ++lag) {
        const double previous = -difference(lag - 1);
        const double current  = -difference(lag);
        const double next     = -difference(lag + 1);

        if (current > previous && current > next && current > floor) {
            const double offset = 0.5 * (previous - next) / (previous - 2.0 * current + next);
            const double value  = current - 0.25 * (previous - next) * offset;

            if (value > peak.value) {
                peak.value = value;
                peak.lag   = static_cast<double>(lag - minimumLag) + offset;
            }
        }
    }

    return peak;
}
