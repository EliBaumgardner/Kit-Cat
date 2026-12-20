export module KitCat.Processor:AudioUIBridge;

import "Libraries/JuceProcessor.h";
import std;

import :CommandFifo;

/*
    AudioUIBridge carries what the audio thread played to the editor, which shows live matching and
    MIDI input. It holds three CommandFifo queues: pucks (LivePuck, where the input matched on the
    map and its level), flashes (SliceFlash, a slice that just started) and midiNotes
    (MidiNoteEvent, every note-on and note-off).

    KitCatAudioProcessor::processBlock pushes into the queues, and the editor's 60 Hz timer drains
    them on the message thread. With no editor open the queues fill and drop what follows, so the
    audio thread never waits.
*/

export class AudioUIBridge
{
public:
    enum class NoteKind
    {
        NoteOn,
        NoteOff
    };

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

        NoteKind kind = NoteKind::NoteOff;
    };

    static constexpr int queueCapacity = 64;

    CommandFifo<LivePuck, queueCapacity>      pucks;
    CommandFifo<SliceFlash, queueCapacity>    flashes;
    CommandFifo<MidiNoteEvent, queueCapacity> midiNotes;
};
