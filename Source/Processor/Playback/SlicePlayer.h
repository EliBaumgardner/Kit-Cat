#pragma once

#include "Processor/Corpus/Analysis/CorpusAnalysis.h"
#include "Processor/Channels/CommandFifo.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cstdint>

/*
    The player of corpus audio: 24 slots, each playing one slice's span of a corpus file into the
    output, either as a slice (from the map or a mapped MIDI note) or as a grain the live engine
    chose. A slice fades in and out over the block's fade time; a grain is shaped by a Hann window
    over its whole length, counted in host samples; each is played at the gain it was given. Every
    slot reads its file at the corpus's sample rate converted to the host's, and writes the same
    mono signal to each output channel. Both play to the slice's end, unless the block's length
    is above zero, which sets the length from its start.

    prepare sets the host sample rate, empties the slots and fills the window table. The message
    thread pushes a Command onto commands, whose push returns false when its commandCapacity is
    full: Play fades out the slices playing and starts a new one, and FadeOutAll only fades them
    out; grains are never faded by a command.

    On the audio thread a block runs beginBlock, any number of start calls in time order, then
    endBlock. beginBlock empties every slot when the corpus's generation differs from the one the
    slots were started under, so no slot reads a corpus that has gone, takes the fade and length
    for the block, and applies the queued commands at its first sample. start renders every
    playing slot up to its sample, then starts a slice or a grain there, so a sound started late
    in a block never changes what earlier sounds played before it. It takes a free slot or else
    one of its own kind while any is playing, so live grains never cut off a slice a MIDI note
    started: for a grain the one playing longest, for a slice the one with the lowest fade gain.
    A slot taken over while it sounds moves to a release slot and fades out over
    takeoverFadeSeconds instead of stopping at once. A slice index outside the corpus is ignored.
    endBlock renders the rest of the block. The output buffer holds only the player's sound: each
    stretch is cleared just before it is rendered. A fade never lasts less than one sample.
    Wherever the Hann windows of the grains sounding add up to more than 1, every grain is divided
    by their sum, so overlapping grains sound at the level of one grain and a lone grain, at an
    onset, at its own.

    The editor pushes Play from CorpusMap's onSlicePicked and for a key that plays a slice, and
    CorpusLoader pushes FadeOutAll when a job starts.
    KitCatAudioProcessor::processBlock runs the block, starting a slice at the note's velocity for
    each MIDI note-on of a mapped note and a grain for each live match, each at its own sample.
*/

class SlicePlayer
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

    [[nodiscard]] size_t chooseSlot  (SlotKind kind) const noexcept;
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
