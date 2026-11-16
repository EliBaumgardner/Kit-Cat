#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

#include <array>
#include <atomic>
#include <concepts>

/*
    The one-way channel from the audio thread to the screen, which is how live matching and MIDI
    input are shown. It holds three CommandFifos of plain structs: puckFifo carries LivePucks (the
    map position of the slice the input matched, the input's level, and whether the input was
    above the gate), flashFifo carries SliceFlashes (the index of a slice that just started) and
    midiFifo carries MidiNoteEvents (a note number, its velocity, and whether it is a note-on or a
    note-off).

    A CommandFifo is a queue of fixed size with one thread writing and one reading. push copies a
    command in, or drops it and sets overflowed when the queue is full, so the writer never waits.
    drain hands every waiting command, oldest first, to the function it is given, and hasPending
    says whether any are waiting.

    KitCatAudioProcessor::processBlock calls pushFlash and pushPuck for each grain it starts, and
    pushPuck with active false when the input is below the gate. For each MIDI note-on it calls
    pushFlash if the note is mapped and pushMidiNote, and for each note-off pushMidiNote. The
    editor's 60 Hz timerCallback drains the queues on the message thread: flashes and pucks into
    CorpusMap, note events onto the keyboard bar and, for a note-on, to NoteMapper::noteReceived.
    With no editor open the 64-entry queues fill and drop what follows; the audio thread never
    locks, allocates or posts a message.
*/

template <typename Command, int Capacity = 256>
class CommandFifo
{
public:
    void push (const Command& command)
    {
        const juce::AbstractFifo::ScopedWrite scope = fifo.write(1);

        if (scope.blockSize1 > 0) {
            buffer[static_cast<size_t>(scope.startIndex1)] = command;
        } else {
            overflowed.store(true, std::memory_order_relaxed);
        }
    }

    template <std::invocable<const Command&> ApplyCommand>
    void drain (ApplyCommand&& apply)
    {
        const juce::AbstractFifo::ScopedRead scope = fifo.read(fifo.getNumReady());

        for (int index = 0; index < scope.blockSize1; ++index) {
            apply(buffer[static_cast<size_t>(scope.startIndex1 + index)]);
        }

        for (int index = 0; index < scope.blockSize2; ++index) {
            apply(buffer[static_cast<size_t>(scope.startIndex2 + index)]);
        }
    }

    bool hasPending () const
    {
        return fifo.getNumReady() > 0;
    }

    std::atomic<bool> overflowed { false };

private:
    juce::AbstractFifo fifo { Capacity };

    std::array<Command, Capacity> buffer {};
};

class AudioUIBridge
{
public:
    struct LivePuck
    {
        juce::Point<float> position;

        float rms = 0.0f;

        bool active = false;
    };

    struct SliceFlash
    {
        int sliceIndex = -1;
    };

    struct MidiNoteEvent
    {
        int noteNumber = 0;

        float velocity = 0.0f;

        bool isNoteOn = false;
    };

    void pushPuck     (juce::Point<float> position, float rms, bool active);
    void pushFlash    (int sliceIndex);
    void pushMidiNote (int noteNumber, float velocity, bool isNoteOn);

    CommandFifo<LivePuck, 64>      puckFifo;
    CommandFifo<SliceFlash, 64>    flashFifo;
    CommandFifo<MidiNoteEvent, 64> midiFifo;
};
