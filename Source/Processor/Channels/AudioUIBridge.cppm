export module KitCat.Processor:AudioUIBridge;

import KitCat.Libraries;
import std;

import :CommandFifo;

/*
    The one-way channel from the audio thread to the screen, which is how live matching and MIDI
    input are shown. It holds three CommandFifos of plain structs: pucks carries LivePucks (the
    map position of the slice the input matched, the input's level, and whether the input was
    above the gate), flashes carries SliceFlashes (the index of a slice that just started) and
    midiNotes carries MidiNoteEvents (a note number, its velocity, and its NoteKind, on or off).

    KitCatAudioProcessor::processBlock pushes a flash and a puck for each grain it starts, and a
    puck with active false when the input is below the gate. For each MIDI note-on it pushes a
    flash if the note is mapped and a note event, and for each note-off a note event. The editor's
    60 Hz timerCallback drains the queues on the message thread: flashes and pucks into CorpusMap,
    note events onto the keyboard bar and, for a note-on, to MappingSession::noteReceived. With no
    editor open the queues fill and drop what follows, which the editor reads back as dropped
    counts; the audio thread never locks, allocates or posts a message.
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
