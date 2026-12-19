module;

#include <flucoma/algorithms/public/DCT.hpp>
#include <flucoma/algorithms/public/MelBands.hpp>
#include <flucoma/algorithms/public/STFT.hpp>
#include <flucoma/algorithms/util/FFT.hpp>
#include <flucoma/data/FluidMemory.hpp>
#include <flucoma/data/TensorTypes.hpp>

export module KitCat.Processor:TargetAnalyser;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

/*
    The analyser of one window of live input. From up to windowSize samples it produces a
    TargetFeatures: the window's level (rms), its MFCCs (coefficients describing the shape of its
    spectrum, of the same kind SliceAnalysis keeps for each slice), and its pitch as a fractional
    MIDI note with a confidence from 0 to 1.

    prepare takes Settings (the sample rate and the window, hop, mel band and coefficient counts)
    and sizes every buffer; it allocates, so it runs from prepareToPlay. A window size that is not
    a power of two from minimumWindowSize to maximumWindowSize, a hop outside 1 to the window, or a
    band or coefficient count outside its range is a programming error: it asserts, and is brought
    into range. processFrame analyses one window into those buffers without allocating: readWindow
    copies it in, zero-padded, and measures its level. A window quieter than 1e-5 gets its level
    only, with no MFCCs or pitch. The pitch step, detectPitch, is FluCoMa's YINFFT rewritten onto
    the buffers prepare made, because FluCoMa's own version allocates on every frame:
    differenceFunction forms YIN's cumulative mean normalised difference through an FFT of the
    squared magnitudes, and findPeak picks its highest interpolated peak between the lags of
    maximumFrequency and minimumFrequency.

    LiveInput prepares it at the corpus rate, SliceAnalysis::sampleRate, for maximumCoefficients,
    so the live window has every coefficient a corpus can have whatever the analysis settings
    are, and calls processFrame on the audio thread once per hop, on the last 1024 input samples
    resampled to the corpus rate. TargetMatcher compares as many coefficients as the corpus has.
*/

export class TargetAnalyser
{
public:
    struct Settings;
    struct TargetFeatures;

    TargetAnalyser();

    void prepare (const Settings& settings);

    [[nodiscard]] TargetFeatures processFrame (const float* windowSamples, int sampleCount) noexcept;

    static constexpr int maximumCoefficients     = SliceAnalysis::maximumCoefficientCount;
    static constexpr int minimumWindowSize       = 64;
    static constexpr int maximumWindowSize       = 8192;
    static constexpr int maximumBandCount        = 128;
    static constexpr int defaultWindowSize       = 1024;
    static constexpr int defaultHopSize          = 256;
    static constexpr int defaultBandCount        = 40;
    static constexpr int defaultCoefficientCount = 13;
    static constexpr int defaultBinCount         = defaultWindowSize / 2 + 1;

    static constexpr float silenceLevel = 1e-5f;

    static constexpr double minimumFrequency = SliceAnalysis::defaultMinimumFrequency;
    static constexpr double maximumFrequency = SliceAnalysis::defaultMaximumFrequency;

    struct Settings
    {
        double sampleRate = SliceAnalysis::sampleRate;

        int windowSize       = defaultWindowSize;
        int hopSize          = defaultHopSize;
        int bandCount        = defaultBandCount;
        int coefficientCount = defaultCoefficientCount;
    };

    struct TargetFeatures
    {
        float rms = 0.0f;

        double pitchNote       = 0.0;
        double pitchConfidence = 0.0;

        int coefficientCount = 0;

        std::array<double, maximumCoefficients> mfccs {};
    };

private:
    struct PitchPeak;

    void detectPitch (TargetFeatures& features);

    [[nodiscard]] float     readWindow         (const float* windowSamples, int sampleCount) noexcept;
    [[nodiscard]] double    differenceFunction () noexcept;
    [[nodiscard]] PitchPeak findPeak           (fluid::index minimumLag, fluid::index maximumLag) const noexcept;

    struct PitchPeak
    {
        double lag   = -1.0;
        double value = std::numeric_limits<double>::lowest();
    };

    double sampleRate = 44100.0;

    int windowSize       = defaultWindowSize;
    int fftSize          = defaultWindowSize;
    int hopSize          = defaultHopSize;
    int bandCount        = defaultBandCount;
    int coefficientCount = defaultCoefficientCount;

    fluid::index binCount = defaultBinCount;

    fluid::RealVector inputBuffer;
    fluid::RealVector magnitude;
    fluid::RealVector mels;
    fluid::RealVector coefficients;

    fluid::ComplexVector spectrum;

    Eigen::ArrayXd squareMagnitude;
    Eigen::ArrayXd mirroredSquareMagnitude;
    Eigen::ArrayXd difference;

    fluid::algorithm::STFT stft;

    fluid::algorithm::MelBands bands;

    fluid::algorithm::DCT dct;

    fluid::algorithm::FFT pitchFFT;
};
