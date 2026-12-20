export module KitCat.Editor:MappingSession;

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import std;

import :KeyboardBar;

/*
    MappingSession holds the rules for editing NoteMappings from the keyboard bar, the map and
    received MIDI notes. It holds no widgets, so every rule can be tested on its own. Each call
    returns a Result, which KitCatAudioProcessorEditor shows on the keyboard bar and the map, and
    describe turns into status text.

    A key and a slice become a mapping whichever the user chooses first. selectedKey and
    selectedSlice hold the choice in progress, -1 for none. A key reached by dragging only plays its
    slice. noteReceived maps a MIDI note only when MIDI learn is on, a slice is selected and no key
    is. Every edit is one undo step on undoManager.

    corpusChanged clears selectedSlice, because a slice index names a slice only within the corpus
    it came from. A slice outside the corpus is never selected or mapped.
*/

export class MappingSession
{
public:
    enum class Outcome;
    struct Result;

    MappingSession(NoteMappings& noteMappings, juce::UndoManager& undoManager);

    Result sliceSelected   (int sliceIndex);
    Result keyPressed      (int noteNumber, KeyboardBar::KeyGesture gesture);
    Result keyRightClicked (int noteNumber);
    Result noteReceived    (int noteNumber);
    Result unmapSelection  ();
    Result clearAll        ();

    void corpusChanged (int newSliceCount);

    [[nodiscard]] bool canUnmap () const;

    [[nodiscard]] static juce::String describe (const Result& result);

    enum class Outcome
    {
        None,
        Mapped,
        Played,
        KeySelected,
        SliceSelected,
        Showing,
        UnmappedNote,
        UnmappedSlice,
        Cleared
    };

    struct Result
    {
        Outcome outcome = Outcome::None;

        int note       = -1;
        int slice      = -1;
        int playSlice  = -1;
        int flashSlice = -1;
    };

    int selectedKey   = -1;
    int selectedSlice = -1;

private:
    Result map (int noteNumber, int sliceIndex);

    NoteMappings& noteMappings;

    juce::UndoManager& undoManager;

    int sliceCount = 0;
};
