export module KitCat.Editor:MappingSession;

import "JuceKit/JuceInterface.h";
import KitCat.Processor;
import std;

import :KeyboardBar;

/*
    MappingSession pairs a recorded slice with the key that plays it. The user can choose either
    first. With Learn on, an incoming MIDI note can complete the assignment when a slice is
    selected and no key is selected. With Learn off, incoming notes only play existing
    assignments.

    Loading another recording clears the selected slice because the same number can identify a
    different sound.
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
