export module KitCat.Processor:TargetMatcher;

import "JuceKit/JuceProcessor.h";
import KitCat.Analysis;
import std;

import :TargetAnalyser;

/*
    TargetMatcher chooses a recorded slice to answer the live input. It scores timbre, adds pitch
    when both sounds have a reliable estimate and can penalise recent choices. With one candidate
    the best score wins. With several, the closer matches have better odds, so the same input can
    produce different grains.
*/

export class TargetMatcher
{
public:
    struct MatchResult;
    struct Settings;

    TargetMatcher();

    [[nodiscard]] MatchResult match (const TargetAnalyser::TargetFeatures& features, const CorpusAnalysis::Result& corpus, const Settings& settings) noexcept;

    void reset () noexcept;

    struct MatchResult
    {
        int sliceIndex = -1;

        juce::Point<float> mapPosition;

        float rms = 0.0f;
    };

    struct Settings
    {
        double pitchWeight       = 0.0;
        double repetitionPenalty = 0.0;

        int candidateCount = 1;
    };

    static constexpr int maximumCandidates = 16;
    static constexpr int recentHistorySize = 8;

private:
    using Target     = std::array<double, TargetAnalyser::maximumCoefficients>;
    using Candidates = CorpusIndex::CandidateList<maximumCandidates>;
    using Recent     = std::array<int, recentHistorySize>;

    [[nodiscard]] bool        canMatch        (const CorpusAnalysis::Result& corpus) noexcept;
    [[nodiscard]] int         selectCandidate (const Candidates& candidates) noexcept;
    [[nodiscard]] MatchResult recordMatch     (const Candidates& candidates, const CorpusAnalysis::Result& corpus, float rms) noexcept;

    struct SliceDistance
    {
        [[nodiscard]] double operator() (int sliceIndex) const noexcept;

        const CorpusAnalysis::Result& corpus;
        const Target&                 target;
        const Recent&                 recentSlices;

        std::size_t coefficients = 0;

        double targetNote = 0.0;
        double pitchShare = 0.0;
        double penalty    = 0.0;

        bool targetVoiced = false;
    };

    Target target {};
    Recent recentSlices {};

    std::size_t recentIndex = 0;

    std::uint64_t matchedGeneration = 0;

    std::uint32_t randomState = randomSeed;

    static constexpr double pitchDistanceScale     = 10.0;
    static constexpr double repetitionPenaltyScale = 4.0;
    static constexpr double weightFloor            = 1e-4;

    static constexpr std::uint32_t randomSeed       = 123456789;
    static constexpr std::uint32_t randomMultiplier = 1664525u;
    static constexpr std::uint32_t randomIncrement  = 1013904223u;
    static constexpr std::uint32_t randomMask       = 0x00ffffff;
    static constexpr std::uint32_t randomRange      = 0x01000000;
};
