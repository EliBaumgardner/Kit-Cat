export module KitCat.Processor:NoteMappings;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

import :StateIdentifiers;

/*
    NoteMappings stores the number of the recorded slice each MIDI key plays. Undo and project
    restore replace the saved assignments as a group. A listener copies each assignment into an
    atomic value so the audio thread can look up a note without reading the editable document.
*/

export class NoteMappings : private juce::ValueTree::Listener
{
public:
    NoteMappings(juce::ValueTree settings, juce::UndoManager& undoManager);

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

    JuceKit::TreeWatcher settingsWatcher { *this, settings };
};
