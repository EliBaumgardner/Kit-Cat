#include "Audio/TargetMatcher.h"

#include "Analysis/CorpusIndexSearch.h"

#include <algorithm>
#include <cmath>

TargetMatcher::TargetMatcher()
{
    reset();
}

TargetMatcher::MatchResult TargetMatcher::match(const TargetAnalyser::TargetFeatures& features, const CorpusAnalysis::Result& corpus, double pitchWeight, int candidateCount,
                                                double repetitionPenalty) noexcept
{
    const CorpusIndex& index = corpus.index;

    MatchResult result;

    if (corpus.generation != matchedGeneration) {
        recentSlices.fill(-1);

        matchedGeneration = corpus.generation;
    }

    if (index.empty() || corpus.sampleRate != SliceAnalysis::sampleRate || index.coefficientCount() > static_cast<size_t>(TargetAnalyser::maximumCoefficients)) {
        return result;
    }

    const size_t coefficients = std::min(static_cast<size_t>(std::max(features.coefficientCount, 0)), index.coefficientCount());

    const bool targetVoiced = features.pitchConfidence > SliceAnalysis::voicedConfidence && features.pitchNote > 0.0;

    const double pitchShare  = std::clamp(pitchWeight, 0.0, 1.0);
    const double timbreShare = targetVoiced ? 1.0 - pitchShare : 1.0;
    const double penalty     = std::max(0.0, repetitionPenalty);

    std::array<double, TargetAnalyser::maximumCoefficients> target {};

    Candidates candidates {};

    index.standardise(features.mfccs, static_cast<int>(coefficients), target);

    // Timbre distance over coefficients 1 and up, blended with the pitch distance when both are
    // voiced, then raised for a recently played slice; never below timbreShare times the timbre
    // distance, which is the bound CorpusIndex::search prunes with.
    const auto distanceTo = [&](int sliceIndex) {
        const size_t slice     = static_cast<size_t>(sliceIndex);
        const double sliceNote = index.pitchNote(slice);

        double timbre   = 0.0;
        double distance = 0.0;

        for (size_t coefficient = 1; coefficient < coefficients; ++coefficient) {
            const double offset = target[coefficient] - index.standardised(slice, coefficient);

            timbre += offset * offset;
        }

        distance = timbre;

        if (targetVoiced && corpus.slices[slice].sound.pitchConfidence > SliceAnalysis::voicedConfidence && sliceNote > 0.0) {
            const double octaves = (features.pitchNote - sliceNote) / SliceAnalysis::semitonesPerOctave;

            distance = timbre * (1.0 - pitchShare) + octaves * octaves * (pitchShare * pitchDistanceScale);
        }

        if (penalty > 0.0 && std::find(recentSlices.begin(), recentSlices.end(), sliceIndex) != recentSlices.end()) {
            distance *= 1.0 + penalty * repetitionPenaltyScale;
        }

        return distance;
    };

    const size_t wanted = static_cast<size_t>(std::clamp(candidateCount, 1, maximumCandidates));
    const size_t found  = index.search(target, wanted, timbreShare, distanceTo, candidates);

    if (found == 0) {
        return result;
    }

    const int chosenSlice = selectCandidate(candidates, found);

    recentSlices[recentIndex] = chosenSlice;
    recentIndex               = (recentIndex + 1) % recentHistorySize;

    result.sliceIndex  = chosenSlice;
    result.mapPosition = corpus.slices[static_cast<size_t>(chosenSlice)].position;
    result.rms         = features.rms;

    return result;
}

void TargetMatcher::reset() noexcept
{
    recentSlices.fill(-1);

    recentIndex       = 0;
    matchedGeneration = 0;
    randomState       = randomSeed;
}

int TargetMatcher::selectCandidate(const Candidates& candidates, size_t count) noexcept
{
    std::array<double, maximumCandidates> weights {};

    double totalWeight = 0.0;
    double accumulated = 0.0;
    double target      = 0.0;

    jassert(count >= 1 && count <= candidates.size());

    if (count <= 1) {
        return candidates[0].sliceIndex;
    }

    // Weight each candidate by the inverse of its distance and draw one with a linear congruential step.
    for (size_t index = 0; index < count; ++index) {
        weights[index]  = 1.0 / (candidates[index].distance + weightFloor);
        totalWeight    += weights[index];
    }

    randomState = randomState * randomMultiplier + randomIncrement;
    target      = static_cast<double>(randomState & randomMask) / static_cast<double>(randomRange) * totalWeight;

    for (size_t index = 0; index < count; ++index) {
        accumulated += weights[index];

        if (accumulated >= target) {
            return candidates[index].sliceIndex;
        }
    }

    return candidates[0].sliceIndex;
}
