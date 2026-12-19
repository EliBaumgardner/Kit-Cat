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
    FrameAnalyser runs FluCoMa's steps over one frame of a file for SliceAnalysis: MFCCs through
    STFT, MelBands and DCT, pitch through YINFFT, and in SlicingMode::Onset, onsets through
    OnsetSegmentation. analyse appends what it finds to a SliceAnalysis::Frames.

    SliceAnalysis::analyseFrames sets one up for each file on the worker thread. FrameAnalyser
    allocates, so it never runs on the audio thread; TargetAnalyser is the live counterpart.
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
