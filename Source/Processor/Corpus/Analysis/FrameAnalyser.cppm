module;

#include <flucoma/algorithms/public/DCT.hpp>
#include <flucoma/algorithms/public/MelBands.hpp>
#include <flucoma/algorithms/public/OnsetSegmentation.hpp>
#include <flucoma/algorithms/public/STFT.hpp>
#include <flucoma/algorithms/public/YINFFT.hpp>
#include <flucoma/data/TensorTypes.hpp>

export module KitCat.Analysis:FrameAnalyser;

import KitCat.Libraries;
import std;

import :SliceAnalysis;

/*
    The FluCoMa steps SliceAnalysis runs over each frame of a file, set up once from its settings:
    STFT, magnitude, MelBands and DCT for the frame's MFCCs, YINFFT for its pitch and confidence,
    and, in SlicingMode::Onset, OnsetSegmentation for whether an onset falls on it. analyse takes
    one window of windowSize samples and appends what it finds to a SliceAnalysis::Frames: the
    frame's coefficientCount MFCCs, its pitch and confidence, and the frame's first sample when it
    holds an onset.

    SliceAnalysis::analyseFrames makes one per file, on CorpusLoader's worker thread. It allocates,
    so it never runs on the audio thread; TargetAnalyser is the live counterpart.
*/

export class FrameAnalyser
{
public:
    explicit FrameAnalyser(const SliceAnalysis& settings);

    void analyse (fluid::RealVectorView window, fluid::index frameIndex, SliceAnalysis::Frames& frames);

private:
    const SliceAnalysis& settings;

    fluid::index binCount = 0;
    fluid::index metric   = 0;

    fluid::RealVector magnitude;
    fluid::RealVector mels;
    fluid::RealVector coefficients;
    fluid::RealVector yinOutput;

    fluid::ComplexVector spectrum;

    fluid::algorithm::STFT              stft;
    fluid::algorithm::MelBands          bands;
    fluid::algorithm::DCT               dct;
    fluid::algorithm::OnsetSegmentation onsets;
    fluid::algorithm::YINFFT            yin;
};
