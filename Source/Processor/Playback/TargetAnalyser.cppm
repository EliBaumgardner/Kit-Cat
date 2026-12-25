export module KitCat.Processor:TargetAnalyser;

import "JuceKit/JuceProcessor.h";
import "Libraries/FluCoMa.h";
import KitCat.Analysis;
import std;

/*
    TargetAnalyser describes the sound in the latest window of live input. The processor uses its
    level to ignore quiet passages and passes its timbre and pitch to TargetMatcher for comparison
    with recorded slices. The analyser reserves its working memory before playback so switching
    recordings needs no new buffers on the audio thread.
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
