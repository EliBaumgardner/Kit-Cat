#pragma once

#include "Analysis/CorpusAnalysis.h"
#include "Audio/TargetAnalyser.h"

#include <array>
#include <cstdint>

/*
    The chooser of the corpus slice that answers a window of live input. match takes the window's
    TargetFeatures and a corpus, finds the candidateCount slices closest to it, picks one of them
    at random with closer ones more likely, and returns its index, its map position and the
    input's level. It remembers the last 8 slices it chose, and forgets them when the corpus's
    generation changes, so slices of a new corpus are never held back by an old one's.

    Closeness is the distance between the window's MFCCs and each slice's, both standardised with
    the corpus's CorpusIndex, leaving out the first coefficient, which mostly follows loudness.
    When the window and the slice both have a pitch read with confidence above
    SliceAnalysis::voicedConfidence, pitchWeight (0 to 1) moves the distance from timbre toward
    the difference in octaves. A slice among the last 8 has its distance multiplied by
    1 + 4 x repetitionPenalty. CorpusIndex::search walks the KD-tree with fixed arrays, so match
    never allocates. reset forgets the recent slices and restarts the random sequence.

    KitCatAudioProcessor::processBlock calls match on the audio thread for each hop above the input
    gate, and prepareToPlay calls reset. A sliceIndex of -1 means the corpus has no index, was
    made at a rate other than SliceAnalysis::sampleRate, or has more MFCCs than
    TargetAnalyser::maximumCoefficients; CorpusAnalysis::validate refuses such a corpus, so this
    is a second guard.
*/

class TargetMatcher
{
public:
    struct MatchResult
    {
        int sliceIndex = -1;

        juce::Point<float> mapPosition;

        float rms = 0.0f;
    };

    TargetMatcher();

    [[nodiscard]] MatchResult match (const TargetAnalyser::TargetFeatures& features, const CorpusAnalysis::Result& corpus, double pitchWeight, int candidateCount,
                                     double repetitionPenalty) noexcept;

    void reset () noexcept;

    static constexpr int maximumCandidates = 16;
    static constexpr int recentHistorySize = 8;

private:
    using Candidates = std::array<CorpusIndex::Candidate, maximumCandidates>;

    [[nodiscard]] int selectCandidate (const Candidates& candidates, size_t count) noexcept;

    std::array<int, recentHistorySize> recentSlices {};

    size_t recentIndex = 0;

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
