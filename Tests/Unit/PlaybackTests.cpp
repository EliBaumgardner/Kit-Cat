#include <catch2/catch_test_macros.hpp>

#include "Audio/CorpusPublisher.h"
#include "Audio/SlicePlayer.h"
#include "TestCorpus.h"

TEST_CASE("a grain that finds every slot busy takes over another grain and leaves the slice playing", "[playback]")
{
    constexpr double sampleRate = 44100.0;

    constexpr int blockSize = 512;

    constexpr float fullGain   = 1.0f;
    constexpr float silentGain = 0.0f;

    const CorpusAnalysis::Result corpus = makeTestCorpus(SlicePlayer::slotCount + 1, 5);

    SlicePlayer player;

    juce::AudioBuffer<float> buffer(1, blockSize);

    player.prepare(sampleRate);
    player.start(SlicePlayer::SlotKind::Slice, 0, fullGain, corpus, 0);

    buffer.clear();

    player.render(buffer, &corpus);

    for (int slice = 1; slice < SlicePlayer::slotCount; ++slice) {
        player.start(SlicePlayer::SlotKind::Grain, slice, silentGain, corpus, 0);
    }

    buffer.clear();

    player.render(buffer, &corpus);

    player.start(SlicePlayer::SlotKind::Grain, SlicePlayer::slotCount, silentGain, corpus, 0);

    buffer.clear();

    player.render(buffer, &corpus);

    CHECK(buffer.getMagnitude(0, 0, blockSize) > 0.0f);
}

TEST_CASE("a slice that finds every slot busy takes over another slice and leaves the grain playing", "[playback]")
{
    constexpr double sampleRate = 44100.0;

    constexpr int blockSize = 512;

    constexpr float fullGain   = 1.0f;
    constexpr float silentGain = 0.0f;

    const CorpusAnalysis::Result corpus = makeTestCorpus(SlicePlayer::slotCount + 1, 5);

    SlicePlayer player;

    juce::AudioBuffer<float> buffer(1, blockSize);

    player.prepare(sampleRate);
    player.start(SlicePlayer::SlotKind::Grain, 0, fullGain, corpus, 0);

    buffer.clear();

    player.render(buffer, &corpus);

    for (int slice = 1; slice < SlicePlayer::slotCount; ++slice) {
        player.start(SlicePlayer::SlotKind::Slice, slice, silentGain, corpus, 0);
    }

    buffer.clear();

    player.render(buffer, &corpus);

    player.start(SlicePlayer::SlotKind::Slice, SlicePlayer::slotCount, silentGain, corpus, 0);

    buffer.clear();

    player.render(buffer, &corpus);

    CHECK(buffer.getMagnitude(0, 0, blockSize) > 0.0f);
}

TEST_CASE("a corpus replaced while a block runs is freed soon after the block ends and before any later publish", "[publisher]")
{
    constexpr int pollIntervalMilliseconds = 20;
    constexpr int freeTimeoutMilliseconds  = 2000;

    CorpusPublisher publisher;

    std::shared_ptr<CorpusAnalysis::Result> first  = std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(10, 1));
    std::shared_ptr<CorpusAnalysis::Result> second = std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(10, 2));

    const std::weak_ptr<CorpusAnalysis::Result> firstCorpus = first;

    const juce::uint32 deadline = juce::Time::getMillisecondCounter() + freeTimeoutMilliseconds;

    publisher.publish(std::move(first));

    {
        const CorpusPublisher::BlockScope block { publisher };

        publisher.publish(std::move(second));
    }

    while (! firstCorpus.expired() && juce::Time::getMillisecondCounter() < deadline) {
        juce::Thread::sleep(pollIntervalMilliseconds);

        juce::Timer::callPendingTimersSynchronously();
    }

    CHECK(firstCorpus.expired());
}
