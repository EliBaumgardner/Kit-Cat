export module KitCat.Processor:AudioUIBridge;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;


/*
    AudioUIBridge carries live matches, slice starts and incoming MIDI notes from the audio thread
    to the editor. The editor reads the queues on a timer to update the map and keyboard and handle
    MIDI Learn. A full queue drops new events. A missed note can affect Learn even though the
    processor already handled playback.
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

    JuceKit::CommandFifo<LivePuck, queueCapacity>      pucks;
    JuceKit::CommandFifo<SliceFlash, queueCapacity>    flashes;
    JuceKit::CommandFifo<MidiNoteEvent, queueCapacity> midiNotes;
};
