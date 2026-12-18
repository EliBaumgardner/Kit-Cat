#pragma once

#include "Processor/Document/StateIdentifiers.h"

#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <functional>
#include <limits>

/*
    The table of which corpus slice each of the 128 MIDI notes plays. sliceFor gives a note's
    slice: the index of its slice in the corpus, or unmapped when the note plays nothing or is not
    a MIDI note (0 to 127). The table is saved in the settings ValueTree as the text of its
    MidiMappings property, one note:slice pair for each mapped note ("60:4,64:9"), and kept a
    second time in 128 atomics, because the audio thread can read neither the tree nor a string.

    map, unmapNote, unmapSlice and clear each write the changed table to that property through the
    UndoManager, and none of them stores into the atomics. Whenever the property changes, by one
    of those calls, an undo, a redo or a restored state, the text is read back and onChanged is
    called. Reading skips a pair whose note is not 0 to 127, whose slice is not a whole number
    from 0 to maximumSlice, or that has no colon. firstNoteFor gives the lowest note that plays a
    slice. isLearnEnabled and setLearnEnabled read and write MidiLearn: whether a MIDI note-on
    maps to the selected slice. It is on unless a state turned it off, and is not undoable.

    KitCatAudioProcessor owns it and calls sliceFor in processBlock, on the audio thread, for each
    MIDI note-on; everything else runs on the message thread. MappingSession makes the edits, and
    the editor assigns onChanged while its window is open. A mapping holds only a slice's index,
    so after another corpus is loaded a note plays whichever slice has that index there.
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

    void setLearnEnabled (bool enabled);

    [[nodiscard]] int  sliceFor       (int noteNumber) const noexcept;
    [[nodiscard]] int  firstNoteFor   (int sliceIndex) const;
    [[nodiscard]] bool isLearnEnabled () const;

    std::function<void()> onChanged;

    static constexpr int noteCount    = 128;
    static constexpr int unmapped     = -1;
    static constexpr int maximumSlice       = std::numeric_limits<int>::max() - 1;
    static constexpr int maximumSliceDigits = 10;

private:
    [[nodiscard]] static int parseSlice (const juce::String& text);

    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;
    void write                    (const std::array<int, noteCount>& table);

    std::array<int, noteCount> readTable () const;

    juce::ValueTree settings;

    juce::UndoManager& undoManager;

    std::array<std::atomic<int>, noteCount> slices;
};
