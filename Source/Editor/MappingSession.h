#pragma once

#include "Processor/Document/NoteMappings.h"
#include "Editor/KeyboardBar.h"

#include <juce_data_structures/juce_data_structures.h>

/*
    The rules for editing NoteMappings from the keyboard and the map, with the selection they
    work on: selectedKey (a MIDI note, or -1) and selectedSlice (a slice of the current corpus, or
    -1). It holds no widgets, so every rule can be tested on its own; each call returns a Result
    saying what happened (its Outcome, the note and slice concerned, and a slice to play or flash),
    and describe turns a Result into the status text the keyboard bar shows.

    A key and a slice become a mapping whichever is chosen first. sliceSelected, for a press on a
    dot, selects the slice and maps the selected key to it, or with no key selected selects the
    key that already plays it. A key pressed maps the key to the selected slice and plays it,
    unless no slice is selected or the key is the selected one; then it plays the slice the key
    has and selects both, or selects the key when it has none. A key a drag across the keyboard
    reaches only plays the slice the key has: it never maps or selects. noteReceived, for a MIDI
    note-on, maps the note to the selected slice when MIDI learn is on and no key is selected, and
    otherwise selects the note's key and slice; it plays nothing, because processBlock already
    has. keyRightClicked, unmapSelection and clearAll remove mappings; clearAll also clears both
    selections. Every edit is one undo step: it begins a new transaction on undoManager first.

    corpusChanged takes the new corpus's slice count and clears selectedSlice, whose index meant a
    slice of the old corpus; a slice outside the count is never selected or mapped.

    KitCatAudioProcessorEditor owns it, calls each function from the component callback it
    answers, and shows each Result on the keyboard bar and the map. It runs on the message thread.
*/

class MappingSession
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
