module;

#include <flucoma/algorithms/public/DCT.hpp>
#include <flucoma/algorithms/public/MelBands.hpp>
#include <flucoma/algorithms/public/OnsetSegmentation.hpp>
#include <flucoma/algorithms/public/STFT.hpp>
#include <flucoma/algorithms/public/YINFFT.hpp>
#include <flucoma/data/FluidMemory.hpp>
#include <flucoma/data/TensorTypes.hpp>

module KitCat.Analysis;

import KitCat.Libraries;
import std;

FrameAnalyser::FrameAnalyser(const SliceAnalysis& settings)
    : settings    (settings),
      binCount    (settings.fftSize / 2 + 1),
      metric      (static_cast<fluid::index>(settings.onsetMetric)),
      magnitude   (binCount),
      mels        (settings.bandCount),
      coefficients(settings.coefficientCount),
      yinOutput   (2),
      spectrum    (binCount),
      stft        (settings.windowSize, settings.fftSize, settings.hopSize),
      bands       (settings.bandCount, settings.fftSize),
      dct         (settings.bandCount, settings.coefficientCount),
      onsets      (settings.fftSize, SliceAnalysis::maximumFilterSize),
      yin         (binCount)
{
    bands.init(settings.minimumFrequency, settings.maximumFrequency, settings.bandCount, binCount, SliceAnalysis::sampleRate, settings.windowSize);
    dct.init(settings.bandCount, settings.coefficientCount);
    onsets.init(settings.windowSize, settings.fftSize, settings.filterSize);
}

void FrameAnalyser::analyse(fluid::RealVectorView window, fluid::index frameIndex, SliceAnalysis::Frames& frames)
{
    const bool findsOnsets = settings.slicingMode == SliceAnalysis::SlicingMode::Onset;

    stft.processFrame(window, spectrum);
    fluid::algorithm::STFT::magnitude(spectrum, magnitude);
    bands.processFrame(magnitude, mels, false, false, true, fluid::FluidDefaultAllocator());
    dct.processFrame(mels, coefficients);
    yin.processFrame(magnitude, yinOutput, settings.minimumFrequency, settings.maximumFrequency, SliceAnalysis::sampleRate, fluid::FluidDefaultAllocator());

    frames.mfccs.insert(frames.mfccs.end(), coefficients.begin(), coefficients.end());
    frames.pitches.push_back(yinOutput(0));
    frames.confidences.push_back(yinOutput(1));

    if (findsOnsets && onsets.processFrame(window, metric, settings.filterSize, settings.threshold, settings.minimumSliceFrames, 0) > 0.0) {
        frames.onsetSamples.push_back(frameIndex * settings.hopSize);
    }
}
