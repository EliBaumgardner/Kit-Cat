#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

import "Libraries/JuceProcessor.h";
import KitCat.Analysis;
import KitCat.Processor;
import KitCat.TestSupport;
import std;

namespace
{
TargetAnalyser::TargetFeatures randomFeatures(juce::Random& random, int coefficientCount, double pitch)
{
    TargetAnalyser::TargetFeatures features;

    features.rms              = 0.5f;
    features.coefficientCount = coefficientCount;
    features.pitchNote        = 69.0 + 12.0 * std::log2(pitch / 440.0);
    features.pitchConfidence  = 0.9;

    for (int coefficient = 0; coefficient < coefficientCount; ++coefficient) {
        features.mfccs[static_cast<std::size_t>(coefficient)] = 40.0 * random.nextDouble() - 20.0;
    }

    return features;
}
}

TEST_CASE("the KD-tree search returns the slice an exhaustive search over the same distance returns", "[matching]")
{
    const double pitchWeight = GENERATE(0.0, 0.5, 0.9);

    const CorpusAnalysis::Result corpus = makeTestCorpus(2000, 7);

    const CorpusIndex& index = corpus.index;

    const int coeffCount = static_cast<int>(index.coefficientCount);
    int       mismatches = 0;

    juce::Random random(11);

    TargetMatcher matcher;

    for (int query = 0; query < 300; ++query) {
        const double targetPitch = 80.0 + 920.0 * random.nextDouble();

        const TargetAnalyser::TargetFeatures features = randomFeatures(random, coeffCount, targetPitch);

        std::vector<double> targetStd(static_cast<std::size_t>(coeffCount), 0.0);

        double bestDistance = std::numeric_limits<double>::max();

        int bestSlice = -1;

        for (std::size_t coeff = 0; coeff < static_cast<std::size_t>(coeffCount); ++coeff) {
            targetStd[coeff] = (features.mfccs[coeff] - index.coefficientMean[static_cast<std::size_t>(coeff)]) / index.coefficientDeviation[static_cast<std::size_t>(coeff)];
        }

        for (std::size_t slice = 0; slice < corpus.slices.size(); ++slice) {
            const SliceAnalysis::Slice& sound = corpus.slices[slice].sound;

            double timbre   = 0.0;
            double distance = 0.0;

            for (std::size_t coeff = 1; coeff < static_cast<std::size_t>(coeffCount); ++coeff) {
                const double diff = targetStd[coeff] - (sound.meanMfcc[coeff] - index.coefficientMean[static_cast<std::size_t>(coeff)]) / index.coefficientDeviation[static_cast<std::size_t>(coeff)];

                timbre += diff * diff;
            }

            distance = timbre;

            if (sound.pitchConfidence > 0.3) {
                const double octaves = std::log2(targetPitch / sound.pitch);

                distance = timbre * (1.0 - pitchWeight) + octaves * octaves * pitchWeight * 10.0;
            }

            if (distance < bestDistance) {
                bestDistance = distance;
                bestSlice    = static_cast<int>(slice);
            }
        }

        if (matcher.match(features, corpus, { pitchWeight, 0.0, 1 }).sliceIndex != bestSlice) {
            mismatches += 1;
        }
    }

    INFO("pitch weight " << pitchWeight);
    CHECK(mismatches == 0);
}

TEST_CASE("a variation above one spreads the matches of one live frame over several slices", "[matching]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(200, 3);

    juce::Random random(5);

    const TargetAnalyser::TargetFeatures features = randomFeatures(random, static_cast<int>(corpus.index.coefficientCount), 440.0);

    TargetMatcher single;
    TargetMatcher varied;

    std::set<int> singleSlices;
    std::set<int> variedSlices;

    for (int query = 0; query < 200; ++query) {
        singleSlices.insert(single.match(features, corpus, { 0.0, 0.0, 1 }).sliceIndex);
        variedSlices.insert(varied.match(features, corpus, { 0.0, 0.0, 4 }).sliceIndex);
    }

    CHECK(singleSlices.size() == 1);
    CHECK(variedSlices.size() > 1);
    CHECK(variedSlices.size() <= 4);
}

TEST_CASE("the repetition penalty moves a repeated frame off the slice it just played", "[matching]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(200, 3);

    juce::Random random(9);

    const TargetAnalyser::TargetFeatures features = randomFeatures(random, static_cast<int>(corpus.index.coefficientCount), 440.0);

    TargetMatcher withoutPenalty;
    TargetMatcher withPenalty;

    const int first = withoutPenalty.match(features, corpus, { 0.0, 0.0, 1 }).sliceIndex;

    REQUIRE(first >= 0);
    CHECK(withoutPenalty.match(features, corpus, { 0.0, 0.0, 1 }).sliceIndex == first);

    CHECK(withPenalty.match(features, corpus, { 0.0, 1.0, 1 }).sliceIndex == first);
    CHECK(withPenalty.match(features, corpus, { 0.0, 1.0, 1 }).sliceIndex != first);
}

TEST_CASE("a new corpus clears the slices the repetition penalty remembers", "[matching]")
{
    CorpusAnalysis::Result corpus = makeTestCorpus(200, 3);

    juce::Random random(9);

    const TargetAnalyser::TargetFeatures features = randomFeatures(random, static_cast<int>(corpus.index.coefficientCount), 440.0);

    TargetMatcher matcher;

    corpus.generation = 1;

    const int first = matcher.match(features, corpus, { 0.0, 1.0, 1 }).sliceIndex;

    corpus.generation = 2;

    CHECK(matcher.match(features, corpus, { 0.0, 1.0, 1 }).sliceIndex == first);
}

TEST_CASE("the matcher refuses a corpus it cannot match against", "[matching]")
{
    CorpusAnalysis::Result corpus = makeTestCorpus(50, 3);

    juce::Random random(9);

    const TargetAnalyser::TargetFeatures features = randomFeatures(random, static_cast<int>(corpus.index.coefficientCount), 440.0);

    TargetMatcher matcher;

    CorpusAnalysis::Result empty;

    CHECK(matcher.match(features, empty, { 0.5, 0.5, 4 }).sliceIndex == -1);

    corpus.sampleRate = 48000.0;

    CHECK(matcher.match(features, corpus, { 0.5, 0.5, 4 }).sliceIndex == -1);
}
