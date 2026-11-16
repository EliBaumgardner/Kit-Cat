#pragma once

#include "Plugin/StateIdentifiers.h"

#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <functional>

/*
    The table of which corpus slice each of the 128 MIDI notes plays. slices holds one number per
    note: the index of its slice in the corpus, or unmapped when the note plays nothing. The table
    is saved in the settings ValueTree as the text of its MidiMappings property, one note:slice
    pair for each mapped note ("60:4,64:9").

    map, unmapNote, unmapSlice and clear each write the changed table to that property through the
    UndoManager, and none of them stores into slices. Whenever the property changes, by one of
    those calls, an undo, a redo or a restored state, the text is read back into slices and
    onChanged is called. firstNoteFor gives the lowest note that plays a slice.

    KitCatAudioProcessor owns it and reads slices in processBlock, on the audio thread, for each
    MIDI note-on; everything else runs on the message thread. NoteMapper makes the edits, and the
    editor assigns onChanged while its window is open. A mapping holds only a slice's index, so
    after another corpus is loaded a note plays whichever slice has that index there.
*/

class NoteMappings : private juce::ValueTree::Listener
{
public:
    NoteMappings(juce::ValueTree settings, juce::UndoManager& undoManager);
    ~NoteMappings() override;

    void map        (int noteNumber, int sliceIndex);
    void unmapNote  (int noteNumber);
    void unmapSlice (int sliceIndex);
    void clear      ();

    int firstNoteFor (int sliceIndex) const;

    std::function<void()> onChanged;

    static constexpr int noteCount = 128;
    static constexpr int unmapped  = -1;

    std::array<std::atomic<int>, noteCount> slices;

private:
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;
    void write                    (const std::array<int, noteCount>& table);

    std::array<int, noteCount> readTable () const;

    juce::ValueTree settings;

    juce::UndoManager& undoManager;
};
