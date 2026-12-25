export module KitCat.Processor:SlicePlayer;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import KitCat.Analysis;
import std;


/*
    SlicePlayer mixes slices triggered by keys and map gestures with the overlapping grains chosen
    by live matching. The processor must supply starts in time order because the player renders up
    to each start before adding the new sound. A late request cannot change samples already
    rendered. When voices run out, a grain replaces another grain if possible, preserving manually
    played sounds.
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

    JuceKit::CommandFifo<Command, 64> commands;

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
