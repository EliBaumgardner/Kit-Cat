export module KitCat.Processor:AudioUIBridge;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;


/*
    AudioUIBridge tells the editor which recorded sound matched the live input, which sound just
    started and which MIDI keys changed. The audio thread writes these updates to queues that the
    editor reads on a timer. Closing the window stops the timer, so a full queue drops new display
    updates instead of making the sound wait.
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
