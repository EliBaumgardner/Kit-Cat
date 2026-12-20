export module KitCat.Processor:SlicePlayer;

import "Libraries/JuceProcessor.h";
import KitCat.Analysis;
import std;

import :CommandFifo;

/*
    SlicePlayer plays corpus audio into the output on the audio thread. It has 24 slots, each
    playing one slice's span of a corpus file. A slot plays either a slice, started from the map, a
    key or a mapped MIDI note, or a grain, started by live matching (SlotKind).

    A slice fades in and out over the crossfade. A grain is shaped by a Hann window over its whole
    length. Where the windows of overlapping grains add up to more than 1, the grains are divided by
    that sum, so dense grains sound at the level of one.

    Each block runs beginBlock, any number of start calls in time order, then endBlock. start
    renders the block up to its sample before starting the sound, so each sound begins at its own
    sample. When no slot is free, start takes over a slot of its own kind, so grains never cut off a
    slice a MIDI note started. The sound it takes over fades out over takeoverFadeSeconds.

    The message thread sends Play and FadeOutAll through the commands FIFO. Each command fades out
    the slices playing, so mouse and key playback sounds one slice at a time. beginBlock empties
    every slot when the corpus generation changes, so no slot reads a corpus that has been replaced.
*/

export class SlicePlayer
{
public:
    struct Command;
    enum class SlotKind;

    void prepare (double sampleRate);

    void beginBlock (juce::AudioBuffer<float>& buffer, const CorpusAnalysis::Result* corpus, double fadeSeconds, double lengthSeconds) noexcept;
    void start      (SlotKind kind, int sliceIndex, float gain, int sampleInBlock) noexcept;
    void endBlock   () noexcept;

    [[nodiscard]] int playingCount (SlotKind kind) const noexcept;

    enum class CommandKind
    {
        Play,
        FadeOutAll
    };

    enum class SlotKind
    {
        Slice,
        Grain
    };

    struct Command
    {
        CommandKind kind = CommandKind::Play;

        int sliceIndex = -1;
    };

    CommandFifo<Command, 64> commands;

    static constexpr int slotCount       = 24;
    static constexpr int hannTableSize   = 1024;
    static constexpr int chunkSize       = 256;

    static constexpr double defaultFadeMilliseconds = 10.0;
    static constexpr double takeoverFadeSeconds     = 0.003;

private:
    struct Slot;

    void renderTo        (int endSample) noexcept;
    void renderChunk     (int firstSample, int endSample) noexcept;
    void sumGrainWindows (int length) noexcept;
    void renderSlot      (Slot& slot, int firstSample, int endSample) const noexcept;
    void release         (const Slot& slot) noexcept;

    [[nodiscard]] std::size_t chooseSlot  (SlotKind kind) const noexcept;
    [[nodiscard]] float  windowAt    (double elapsedSamples, double grainLength) const noexcept;
    [[nodiscard]] float  sampleValue (const Slot& slot, float interpolated, int offset) const noexcept;
    [[nodiscard]] double spanEnd     (const CorpusAnalysis::Slice& slice) const noexcept;

    enum class SlotState
    {
        Idle,
        Playing,
        FadingOut
    };

    struct Slot
    {
        SlotState state = SlotState::Idle;

        SlotKind kind = SlotKind::Slice;

        int fileIndex = 0;

        double position       = 0.0;
        double endPosition    = 0.0;
        double elapsedSamples = 0.0;
        double grainLength    = 0.0;

        float fadeGain   = 1.0f;
        float fadeStep   = 0.0f;
        float targetGain = 1.0f;
    };

    std::array<Slot, slotCount>          slots;
    std::array<Slot, slotCount>          releaseSlots;
    std::array<float, hannTableSize + 1> hannTable {};
    std::array<float, chunkSize>         grainScale {};

    juce::AudioBuffer<float>* output = nullptr;

    const CorpusAnalysis::Result* corpus = nullptr;

    std::uint64_t playingGeneration = 0;

    double hostSampleRate      = 44100.0;
    double fadeSamples         = 441.0;
    double lengthCorpusSamples = 0.0;
    double speed               = 1.0;

    int renderedUpTo = 0;

    static constexpr double minimumFadeSamples = 1.0;
    static constexpr float  releasedFadeGain   = -1.0f;
};
