export module KitCat.Analysis:FrameAnalyser;

import "JuceKit/JuceProcessor.h";
import "Libraries/FluCoMa.h";
import std;

import :SliceAnalysis;

/*
    FrameAnalyser measures pitch and tone over one frame, a short window of samples from a
    recording. It can also detect where a new sound starts so SliceAnalysis knows where to cut.
    The file analysis runs in the background and can request memory as it works. Live input uses
    TargetAnalyser because it needs its buffers ready before playback.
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
