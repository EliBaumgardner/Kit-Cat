export module KitCat.Processor:NoteMappings;

import "Libraries/JuceProcessor.h";
import std;

import :StateIdentifiers;

/*
    NoteMappings is the table of which corpus slice each of the 128 MIDI notes plays. It is saved as
    the MidiMappings property of the settings tree, as note:slice pairs ("60:4,64:9"), and copied
    into 128 atomics because the audio thread can read neither a tree nor a string. processBlock
    reads a note's slice through sliceFor, which gives unmapped for none.

    map, unmapNote, unmapSlice and clear write the property through the UndoManager. Only the
    listener on that property updates the atomics and calls onChanged, so an edit, an undo, a redo
    and a restored state all arrive the same way.

    A mapping names a slice by its index, so after another corpus loads, a note plays whichever
    slice has that index there. isLearnEnabled and setLearnEnabled read and write MidiLearn: whether
    a MIDI note-on maps to the selected slice.
*/

export class NoteMappings : private juce::ValueTree::Listener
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
