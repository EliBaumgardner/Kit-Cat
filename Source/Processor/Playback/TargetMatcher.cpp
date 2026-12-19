module;

#include "Libraries/JuceMacros.h"

module KitCat.Processor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

TargetMatcher::TargetMatcher()
{
    reset();
}

TargetMatcher::MatchResult TargetMatcher::match(const TargetAnalyser::TargetFeatures& features, const CorpusAnalysis::Result& corpus, const Settings& settings) noexcept
{
    const std::size_t featureCount = static_cast<std::size_t>(std::max(features.coefficientCount, 0));
    const std::size_t coefficients = std::min(featureCount, corpus.index.coefficientCount);

    const bool   targetVoiced = features.pitchConfidence > SliceAnalysis::voicedConfidence && features.pitchNote > 0.0;
    const double pitchShare   = std::clamp(settings.pitchWeight, 0.0, 1.0);
    const double penalty      = std::max(0.0, settings.repetitionPenalty);

    const int wanted = std::clamp(settings.candidateCount, 1, maximumCandidates);

    const SliceDistance distanceTo { corpus, target, recentSlices, coefficients, features.pitchNote, pitchShare, penalty, targetVoiced };

    MatchResult result;
    Candidates  candidates;

    candidates.wanted = static_cast<std::size_t>(wanted);

    double timbreShare = 1.0;

    if (! canMatch(corpus)) {
        return result;
    }

    if (targetVoiced) {
        timbreShare = 1.0 - pitchShare;
    }

    target.fill(0.0);

    corpus.index.standardise(features.mfccs, static_cast<int>(coefficients), target);
    corpus.index.search(target, timbreShare, distanceTo, candidates);

    if (candidates.count == 0) {
        return result;
    }

    return recordMatch(candidates, corpus, features.rms);
}

void TargetMatcher::reset() noexcept
{
    recentSlices.fill(-1);

    recentIndex       = 0;
    matchedGeneration = 0;
    randomState       = randomSeed;
}

bool TargetMatcher::canMatch(const CorpusAnalysis::Result& corpus) noexcept
{
    const CorpusIndex& index = corpus.index;

    const bool tooManyCoefficients = index.coefficientCount > static_cast<std::size_t>(TargetAnalyser::maximumCoefficients);

    if (corpus.generation != matchedGeneration) {
        recentSlices.fill(-1);

        matchedGeneration = corpus.generation;
    }

    return ! index.nodes.empty() && corpus.sampleRate == SliceAnalysis::sampleRate && ! tooManyCoefficients;
}

int TargetMatcher::selectCandidate(const Candidates& candidates) noexcept
{
    const std::size_t count = candidates.count;

    std::array<double, maximumCandidates> weights {};

    double totalWeight = 0.0;
    double accumulated = 0.0;
    double draw        = 0.0;

    jassert(count >= 1 && count <= candidates.entries.size());

    if (count <= 1) {
        return candidates.entries[0].sliceIndex;
    }

    for (std::size_t index = 0; index < count; ++index) {
        weights[index]  = 1.0 / (candidates.entries[index].distance + weightFloor);
        totalWeight    += weights[index];
    }

    randomState = randomState * randomMultiplier + randomIncrement;
    draw        = static_cast<double>(randomState & randomMask) / static_cast<double>(randomRange) * totalWeight;

    for (std::size_t index = 0; index < count; ++index) {
        accumulated += weights[index];

        if (accumulated >= draw) {
            return candidates.entries[index].sliceIndex;
        }
    }

    return candidates.entries[0].sliceIndex;
}

TargetMatcher::MatchResult TargetMatcher::recordMatch(const Candidates& candidates, const CorpusAnalysis::Result& corpus, float rms) noexcept
{
    MatchResult result;

    result.sliceIndex  = selectCandidate(candidates);
    result.mapPosition = corpus.slices[static_cast<std::size_t>(result.sliceIndex)].position;
    result.rms         = rms;

    recentSlices[recentIndex] = result.sliceIndex;
    recentIndex               = (recentIndex + 1) % recentHistorySize;

    return result;
}

double TargetMatcher::SliceDistance::operator()(int sliceIndex) const noexcept
{
    const CorpusIndex& index = corpus.index;

    const std::size_t slice     = static_cast<std::size_t>(sliceIndex);
    const double      sliceNote = index.pitchNotes[slice];

    const bool sliceVoiced = corpus.slices[slice].sound.pitchConfidence > SliceAnalysis::voicedConfidence && sliceNote > 0.0;
    const bool recent      = std::find(recentSlices.begin(), recentSlices.end(), sliceIndex) != recentSlices.end();

    double timbre   = 0.0;
    double distance = 0.0;

    for (std::size_t coefficient = 1; coefficient < coefficients; ++coefficient) {
        const double offset = target[coefficient] - index.standardisedMfccs[slice * index.coefficientCount + coefficient];

        timbre += offset * offset;
    }

    distance = timbre;

    if (targetVoiced && sliceVoiced) {
        const double octaves = (targetNote - sliceNote) / SliceAnalysis::semitonesPerOctave;

        distance = timbre * (1.0 - pitchShare) + octaves * octaves * (pitchShare * pitchDistanceScale);
    }

    if (penalty > 0.0 && recent) {
        distance *= 1.0 + penalty * repetitionPenaltyScale;
    }

    return distance;
}
