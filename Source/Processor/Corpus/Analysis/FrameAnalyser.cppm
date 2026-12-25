export module KitCat.Analysis:FrameAnalyser;

import "JuceKit/JuceProcessor.h";
import "Libraries/FluCoMa.h";
import std;

import :SliceAnalysis;

/*
    FrameAnalyser measures a short window of recorded audio during file analysis. Changes between
    windows help locate the start of a sound. SliceAnalysis uses those boundaries to cut the
    recording and combines the pitch and timbre measurements within each slice for later matching.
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
