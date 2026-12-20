export module KitCat.Analysis:SliceAnalysis;

import "Libraries/JuceProcessor.h";
import std;

/*
    SliceAnalysis cuts one audio file into slices and describes each slice's sound. A Slice holds
    its start and end sample, its MFCCs averaged over the frames it covers, and its pitch with a
    confidence. The public members are the analysis settings, with FluCoMa's defaults, and
    settingsError names the first one outside its range.

    analyse reads the file to mono at sampleRate, the one corpus rate (readMonoSamples). A file at a
    higher rate is low-passed forward and backward first (filterBothWays), so nothing folds back and
    no onset moves. A FrameAnalyser then describes every frame on one shared grid (analyseFrames).

    SlicingMode::Onset cuts at every onset above threshold, at least minimumSliceFrames apart.
    SlicingMode::Granular cuts grains of grainSizeMilliseconds every grainHopMilliseconds, which
    overlap when the hop is shorter. A slice's pitch averages only the frames whose confidence is
    above voicedConfidence (measurePitch).

    CorpusAnalysis holds one as slicing and runs it on each file on CorpusLoader's worker thread.
    Loading a saved analysis calls readMonoSamples with the saved length, and a file whose length
    has changed fails with its name followed by changedSuffix.
*/

export class SliceAnalysis
{
public:
    struct Result;
    struct Frames;

    enum class SlicingMode
    {
        Onset,
        Granular
    };

    enum class OnsetMetric
    {
        Energy,
        HighFrequencyContent,
        SpectralFlux,
        ModifiedKullbackLeibler,
        ItakuraSaito,
        Cosine,
        PhaseDeviation,
        WeightedPhaseDeviation,
        ComplexDeviation,
        RectifiedComplexDeviation
    };

    [[nodiscard]] Result analyse        (const juce::File& file, const std::function<bool()>& shouldStop) const;
    [[nodiscard]] Result analyseSamples (std::vector<float> samples, const std::function<bool()>& shouldStop) const;

    void readMonoSamples (const juce::File& file, Result& result, const std::function<bool()>& shouldStop, juce::int64 expectedLength = anyLength) const;

    [[nodiscard]] juce::String settingsError () const;

    struct Slice
    {
        juce::int64 startSample = 0;
        juce::int64 endSample   = 0;

        double pitch           = 0.0;
        double pitchConfidence = 0.0;

        std::vector<double> meanMfcc;
    };

    struct Result
    {
        juce::String error;

        juce::int64 lengthInSamples = 0;

        std::vector<float> samples;
        std::vector<Slice> slices;
    };

    struct Frames
    {
        std::vector<juce::int64> onsetSamples;
        std::vector<double>      mfccs;
        std::vector<double>      pitches;
        std::vector<double>      confidences;
    };

    double threshold             = 0.5;

    double grainSizeMilliseconds = 60.0;
    double grainHopMilliseconds  = 30.0;

    double minimumFrequency      = defaultMinimumFrequency;
    double maximumFrequency      = defaultMaximumFrequency;

    SlicingMode slicingMode = SlicingMode::Onset;

    OnsetMetric onsetMetric = OnsetMetric::Energy;

    int minimumSliceFrames = 2;
    int filterSize         = 5;
    int windowSize         = 1024;
    int fftSize            = 1024;
    int hopSize            = 512;
    int bandCount          = 40;
    int coefficientCount   = 13;

    static constexpr double sampleRate              = 44100.0;
    static constexpr double defaultMinimumFrequency = 20.0;
    static constexpr double defaultMaximumFrequency = 20000.0;

    static constexpr int onsetMetricCount        = 10;
    static constexpr int minimumCoefficientCount = 2;
    static constexpr int maximumCoefficientCount = 40;
    static constexpr int maximumFilterSize       = 101;
    static constexpr int readBlockSize           = 65536;

    static constexpr double antiAliasCutoffRatio = 0.45;
    static constexpr double minimumSourceRate    = 4000.0;
    static constexpr double maximumSourceRate    = 768000.0;

    static constexpr juce::int64 anyLength = -1;

    static constexpr std::array<const char*, onsetMetricCount> onsetMetricNames { "Energy", "High frequency content", "Spectral flux", "Modified Kullback-Leibler",
                                                                                 "Itakura-Saito", "Cosine", "Phase deviation", "Weighted phase deviation",
                                                                                 "Complex deviation", "Rectified complex deviation" };

    static constexpr double voicedConfidence   = 0.3;
    static constexpr double referenceNote      = 69.0;
    static constexpr double referenceFrequency = 440.0;
    static constexpr double semitonesPerOctave = 12.0;

    static constexpr double maximumThreshold         = 1000.0;
    static constexpr double maximumGrainMilliseconds = 60000.0;
    static constexpr double millisecondsPerSecond    = 1000.0;

    static constexpr const char* stoppedError  = "The analysis was stopped";
    static constexpr const char* changedSuffix = " has changed since the analysis was saved";

private:
    using Spans = std::vector<juce::Range<juce::int64>>;

    void collectSlices (const Frames& frames, Result& result) const;

    [[nodiscard]] Frames             analyseFrames (const std::vector<float>& samples, const std::function<bool()>& shouldStop) const;
    [[nodiscard]] Spans              findSpans     (const Frames& frames, juce::int64 lengthInSamples) const;
    [[nodiscard]] Slice              describeSpan  (const Frames& frames, juce::Range<juce::int64> span) const;
    [[nodiscard]] std::vector<float> mixToMono     (juce::AudioFormatReader& reader, juce::int64 sourceLength, const std::function<bool()>& shouldStop) const;

    [[nodiscard]] static juce::String readerError (const juce::File& file, const juce::AudioFormatReader* reader);
    [[nodiscard]] static juce::String lengthError (const juce::File& file, juce::int64 sourceLength, double resampledLength, juce::int64 expectedLength);

    static void measurePitch   (const Frames& frames, juce::Range<juce::int64> frameRange, Slice& slice);
    static void lowerRate      (std::vector<float>& mono, double sourceRate, Result& result);
    static void filterBothWays (std::vector<float>& samples, double sourceRate);
};
