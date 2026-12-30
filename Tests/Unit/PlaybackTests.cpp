import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import KitCat.Analysis;
import KitCat.Processor;
import KitCat.TestSupport;
import std;

/*
    PlaybackTests checks the rendered sound when manually triggered slices and live grains overlap.
    It also checks when playback can release a replaced collection of recordings, including a
    replacement that arrives while a block still uses the old samples.
*/

namespace
{
constexpr int blockSize = 512;

constexpr float fullGain   = 1.0f;
constexpr float silentGain = 0.0f;

constexpr double defaultFade = 0.01;

std::vector<float> renderBlocks(SlicePlayer& player, const CorpusAnalysis::Result& corpus, int blockCount, const std::function<void(int block)>& startSounds,
                                double fadeSeconds = defaultFade, double lengthSeconds = 0.0)
{
    juce::AudioBuffer<float> buffer(1, blockSize);

    std::vector<float> rendered;

    for (int block = 0; block < blockCount; ++block) {
        player.beginBlock(buffer, &corpus, fadeSeconds, lengthSeconds);

        if (startSounds != nullptr) {
            startSounds(block);
        }

        player.endBlock();

        rendered.insert(rendered.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
    }

    return rendered;
}

int lastSoundingSample(const std::vector<float>& samples)
{
    for (std::size_t sample = samples.size(); sample > 0; --sample) {
        if (std::abs(samples[sample - 1]) > 1e-6f) {
            return static_cast<int>(sample - 1);
        }
    }

    return -1;
}

float peak(const std::vector<float>& samples, std::size_t first, std::size_t end)
{
    float largest = 0.0f;

    for (std::size_t sample = first; sample < end && sample < samples.size(); ++sample) {
        largest = std::max(largest, std::abs(samples[sample]));
    }

    return largest;
}
}

TEST_CASE("a grain that finds every slot busy takes over another grain and leaves the slice playing", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(SlicePlayer::slotCount + 1, 5);

    SlicePlayer player;

    player.prepare(44100.0);

    const std::vector<float> rendered = renderBlocks(player, corpus, 3, [&player](int block) {
        if (block == 0) {
            player.start(SlicePlayer::SlotKind::Slice, 0, fullGain, 0);
        }

        for (int slice = 1; block == 1 && slice < SlicePlayer::slotCount; ++slice) {
            player.start(SlicePlayer::SlotKind::Grain, slice, silentGain, 0);
        }

        if (block == 2) {
            player.start(SlicePlayer::SlotKind::Grain, SlicePlayer::slotCount, silentGain, 0);
        }
    });

    CHECK(player.playingCount(SlicePlayer::SlotKind::Slice) == 1);
    CHECK(peak(rendered, 2 * blockSize, 3 * blockSize) > 0.0f);
}

TEST_CASE("a slice that finds every slot busy takes over another slice and leaves the grain playing", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(SlicePlayer::slotCount + 1, 5);

    SlicePlayer player;

    player.prepare(44100.0);

    const std::vector<float> rendered = renderBlocks(player, corpus, 3, [&player](int block) {
        if (block == 0) {
            player.start(SlicePlayer::SlotKind::Grain, 0, fullGain, 0);
        }

        for (int slice = 1; block == 1 && slice < SlicePlayer::slotCount; ++slice) {
            player.start(SlicePlayer::SlotKind::Slice, slice, silentGain, 0);
        }

        if (block == 2) {
            player.start(SlicePlayer::SlotKind::Slice, SlicePlayer::slotCount, silentGain, 0);
        }
    });

    CHECK(player.playingCount(SlicePlayer::SlotKind::Grain) == 1);
    CHECK(peak(rendered, 2 * blockSize, 3 * blockSize) > 0.0f);
}

TEST_CASE("a sound starts at its own sample within the block", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    SlicePlayer player;

    player.prepare(44100.0);

    const std::vector<float> rendered = renderBlocks(player, corpus, 1, [&player](int) { player.start(SlicePlayer::SlotKind::Slice, 0, fullGain, 300); });

    CHECK(peak(rendered, 0, 300) == 0.0f);
    CHECK(peak(rendered, 300, blockSize) > 0.0f);
}

TEST_CASE("a Play command plays its slice and fades out the slice before it", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    SlicePlayer player;

    player.prepare(44100.0);

    REQUIRE(player.commands.push({ SlicePlayer::CommandKind::Play, 0 }));

    (void) renderBlocks(player, corpus, 1, nullptr);

    CHECK(player.playingCount(SlicePlayer::SlotKind::Slice) == 1);

    REQUIRE(player.commands.push({ SlicePlayer::CommandKind::Play, 1 }));

    (void) renderBlocks(player, corpus, 2, nullptr);

    CHECK(player.playingCount(SlicePlayer::SlotKind::Slice) == 1);
}

TEST_CASE("FadeOutAll fades the playing slice over the crossfade, not at once", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    constexpr double fadeSeconds = 0.005;

    const int fadeSamples = juce::roundToInt(fadeSeconds * 44100.0);

    SlicePlayer player;

    player.prepare(44100.0);

    REQUIRE(player.commands.push({ SlicePlayer::CommandKind::Play, 0 }));

    (void) renderBlocks(player, corpus, 2, nullptr, fadeSeconds);

    REQUIRE(player.commands.push({ SlicePlayer::CommandKind::FadeOutAll, -1 }));

    const std::vector<float> rendered = renderBlocks(player, corpus, 2, nullptr, fadeSeconds);

    CHECK(peak(rendered, 0, static_cast<std::size_t>(fadeSamples / 2)) > 0.0f);
    CHECK(peak(rendered, static_cast<std::size_t>(fadeSamples + 1), rendered.size()) == 0.0f);
    CHECK(player.playingCount(SlicePlayer::SlotKind::Slice) == 0);
}

TEST_CASE("a slice length plays past the slice's end into the rest of its file", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    constexpr double lengthSeconds = 0.2;

    SlicePlayer shortPlayer;
    SlicePlayer longPlayer;

    shortPlayer.prepare(44100.0);
    longPlayer.prepare(44100.0);

    const std::vector<float> ownLength = renderBlocks(shortPlayer, corpus, 30, [&shortPlayer](int block) {
        if (block == 0) {
            shortPlayer.start(SlicePlayer::SlotKind::Slice, 0, fullGain, 0);
        }
    });

    const std::vector<float> fixedLength = renderBlocks(longPlayer, corpus, 30, [&longPlayer](int block) {
        if (block == 0) {
            longPlayer.start(SlicePlayer::SlotKind::Slice, 0, fullGain, 0);
        }
    }, defaultFade, lengthSeconds);

    const int sliceLength = static_cast<int>(corpus.slices[0].sound.endSample - corpus.slices[0].sound.startSample);

    CHECK(std::abs(lastSoundingSample(ownLength) - sliceLength) <= 2);
    CHECK(std::abs(lastSoundingSample(fixedLength) - juce::roundToInt(lengthSeconds * 44100.0)) <= 2);
}

TEST_CASE("a grain lasts as long in time at any host rate", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    const double hostRate = 96000.0;

    SlicePlayer player;

    player.prepare(hostRate);

    const std::vector<float> rendered = renderBlocks(player, corpus, 40, [&player](int block) {
        if (block == 0) {
            player.start(SlicePlayer::SlotKind::Grain, 0, fullGain, 0);
        }
    });

    const double sliceSeconds = static_cast<double>(corpus.slices[0].sound.endSample - corpus.slices[0].sound.startSample) / corpus.sampleRate;

    CHECK(std::abs(lastSoundingSample(rendered) - sliceSeconds * hostRate) <= 4.0);
}

TEST_CASE("overlapping grains are scaled so their sum stays at the level of one", "[playback]")
{
    const CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    SlicePlayer lonePlayer;
    SlicePlayer densePlayer;

    lonePlayer.prepare(44100.0);
    densePlayer.prepare(44100.0);

    const std::vector<float> lone = renderBlocks(lonePlayer, corpus, 8, [&lonePlayer](int block) {
        if (block == 0) {
            lonePlayer.start(SlicePlayer::SlotKind::Grain, 0, fullGain, 0);
        }
    });

    const std::vector<float> dense = renderBlocks(densePlayer, corpus, 8, [&densePlayer](int block) {
        densePlayer.start(SlicePlayer::SlotKind::Grain, 0, fullGain, 0);
    });

    CHECK(peak(dense, 0, dense.size()) <= peak(lone, 0, lone.size()) * 1.05f);
}

TEST_CASE("a new corpus generation silences every slot", "[playback]")
{
    CorpusAnalysis::Result corpus = makeTestCorpus(10, 5);

    SlicePlayer player;

    player.prepare(44100.0);

    corpus.generation = 1;

    (void) renderBlocks(player, corpus, 1, [&player](int) { player.start(SlicePlayer::SlotKind::Slice, 0, fullGain, 0); });

    corpus.generation = 2;

    const std::vector<float> rendered = renderBlocks(player, corpus, 1, nullptr);

    CHECK(peak(rendered, 0, rendered.size()) == 0.0f);
}

TEST_CASE("a corpus replaced while a block runs stays alive until the block ends and is freed at the next collection", "[publisher]")
{
    JuceKit::SnapshotPublisher<CorpusAnalysis::Result> publisher;

    std::unique_ptr<CorpusAnalysis::Result> first  = std::make_unique<CorpusAnalysis::Result>(makeTestCorpus(10, 1));
    std::unique_ptr<CorpusAnalysis::Result> second = std::make_unique<CorpusAnalysis::Result>(makeTestCorpus(10, 2));

    publisher.publish(std::move(first));

    const std::weak_ptr<const CorpusAnalysis::Result> firstCorpus = publisher.published;

    {
        const JuceKit::SnapshotPublisher<CorpusAnalysis::Result>::BlockScope block { publisher };

        publisher.publish(std::move(second));

        CHECK_FALSE(firstCorpus.expired());
        CHECK(publisher.collectRetired());
        CHECK_FALSE(firstCorpus.expired());
    }

    CHECK_FALSE(publisher.collectRetired());
    CHECK(firstCorpus.expired());
}

TEST_CASE("a corpus replaced between blocks is freed at once", "[publisher]")
{
    JuceKit::SnapshotPublisher<CorpusAnalysis::Result> publisher;

    std::unique_ptr<CorpusAnalysis::Result> first = std::make_unique<CorpusAnalysis::Result>(makeTestCorpus(10, 1));

    publisher.publish(std::move(first));

    const std::weak_ptr<const CorpusAnalysis::Result> firstCorpus = publisher.published;

    publisher.publish(std::make_unique<CorpusAnalysis::Result>(makeTestCorpus(10, 2)));

    CHECK(firstCorpus.expired());
    CHECK(publisher.published->generation == 2);
}
