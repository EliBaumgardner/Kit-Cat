#include <catch2/catch_test_macros.hpp>

import KitCat.Analysis;
import KitCat.Processor;
import KitCat.TestSupport;
import KitCat.Libraries;
import std;

/*
    CorpusLoader on a processor, waiting on the message loop for each job. writeTone writes a
    one-second tone, and useGrains cuts it into 20 ms grains, enough slices for a map without
    onset detection.
*/

namespace
{
juce::File writeTone(const juce::File& folder, const juce::String& name, double frequency)
{
    const juce::File file = folder.getChildFile(name);

    REQUIRE(writeWav(file, makeSine(frequency, 44100.0, 44100), 44100.0));

    return file;
}

void useGrains(KitCatAudioProcessor& processor)
{
    setParameter(processor, StateIdentifiers::SlicingMode, 1.0f);
    setParameter(processor, StateIdentifiers::GrainSizeMilliseconds, 40.0f);
    setParameter(processor, StateIdentifiers::GrainHopMilliseconds, 20.0f);
}

bool waitForLoader(KitCatAudioProcessor& processor)
{
    return pumpMessagesUntil([&processor] { return processor.corpusLoader.state == CorpusLoader::AnalysisState::Idle; });
}
}

TEST_CASE("an analysed folder is published, its path recorded and its analysis kept for the saved state", "[loader]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    (void) writeTone(temporary.folder, "low.wav", 220.0);
    (void) writeTone(temporary.folder, "high.wav", 880.0);

    useGrains(processor);

    processor.corpusLoader.analyse(temporary.folder);

    REQUIRE(waitForLoader(processor));
    INFO(processor.corpusLoader.statusText);
    REQUIRE(processor.corpusPublisher.published != nullptr);

    CHECK(processor.corpusPublisher.published->files.size() == 2);
    CHECK(processor.settings[StateIdentifiers::CorpusPath].toString() == temporary.folder.getFullPathName());
    CHECK(processor.corpusLoader.savedAnalysis().isNotEmpty());
    CHECK(processor.corpusLoader.longestSliceSeconds.load() > 0.0);
}

TEST_CASE("a failed analysis keeps the last corpus and its path", "[loader]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    (void) writeTone(temporary.folder, "tone.wav", 440.0);

    useGrains(processor);

    processor.corpusLoader.analyse(temporary.folder);

    REQUIRE(waitForLoader(processor));

    const std::shared_ptr<const CorpusAnalysis::Result> first = processor.corpusPublisher.published;

    REQUIRE(first != nullptr);

    processor.corpusLoader.analyse(temporary.folder.getChildFile("missing"));

    REQUIRE(waitForLoader(processor));

    CHECK(processor.corpusPublisher.published == first);
    CHECK(processor.settings[StateIdentifiers::CorpusPath].toString() == temporary.folder.getFullPathName());
    CHECK(processor.corpusLoader.statusText.contains("missing"));
}

TEST_CASE("a newer request supersedes one still running", "[loader]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    const juce::File first  = writeTone(temporary.folder, "first.wav", 330.0);
    const juce::File second = writeTone(temporary.folder, "second.wav", 660.0);

    useGrains(processor);

    processor.corpusLoader.analyse(first);
    processor.corpusLoader.analyse(second);

    REQUIRE(waitForLoader(processor));
    REQUIRE(processor.corpusPublisher.published != nullptr);

    CHECK(processor.corpusPublisher.published->files[0] == second);
    CHECK(processor.settings[StateIdentifiers::CorpusPath].toString() == second.getFullPathName());
}

TEST_CASE("a restored project reopens its saved analysis with the same map", "[loader][state]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;
    KitCatAudioProcessor restored;

    juce::MemoryBlock state;

    (void) writeTone(temporary.folder, "tone.wav", 440.0);

    useGrains(processor);

    processor.corpusLoader.analyse(temporary.folder);

    REQUIRE(waitForLoader(processor));
    REQUIRE(processor.corpusPublisher.published != nullptr);

    processor.getStateInformation(state);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    REQUIRE(waitForLoader(restored));
    REQUIRE(restored.corpusPublisher.published != nullptr);

    const CorpusAnalysis::Result& original = *processor.corpusPublisher.published;
    const CorpusAnalysis::Result& reopened = *restored.corpusPublisher.published;

    REQUIRE(reopened.slices.size() == original.slices.size());

    for (std::size_t slice = 0; slice < original.slices.size(); ++slice) {
        CHECK(reopened.slices[slice].position == original.slices[slice].position);
    }
}

TEST_CASE("a saved analysis that cannot be reopened is made again from the corpus path, with a notice", "[loader][state]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    (void) writeTone(temporary.folder, "tone.wav", 440.0);

    useGrains(processor);

    processor.settings.setProperty(StateIdentifiers::CorpusPath, temporary.folder.getFullPathName(), nullptr);
    processor.corpusLoader.restore("{ \"version\": 1, \"damaged");

    REQUIRE(waitForLoader(processor));

    CHECK(processor.corpusPublisher.published != nullptr);
    CHECK(processor.corpusLoader.statusText.contains("made again"));
}

TEST_CASE("saving with nothing analysed says so instead of writing a file", "[loader]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    const juce::File target = temporary.folder.getChildFile("analysis.json");

    processor.corpusLoader.saveAnalysis(target);

    CHECK_FALSE(target.exists());
    CHECK(processor.corpusLoader.statusText.isNotEmpty());
}
