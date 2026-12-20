export module KitCat.Processor:UnsavedChanges;

import "Libraries/JuceProcessor.h";
import std;

/*
    UnsavedChanges watches the parts of the state that are written to a patch file: the settings
    tree, with the parameters, the note mappings and MIDI learn, and the colour presets. The first
    edit enables saving in PatchControls. Further edits still notify KitCatAudioProcessor so the
    host knows the state has changed again.

    Saving, loading or starting a new patch clears the flag. CorpusPath is left out: a corpus that
    is only reopened from a saved analysis is no edit, so KitCatAudioProcessor sets the flag itself
    when a corpus the user asked for is published.
*/

export class UnsavedChanges : public juce::ValueTree::Listener, public juce::ChangeBroadcaster
{
public:

    void setHasChanges(bool changed);

    void valueTreePropertyChanged   (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded        (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved      (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged (juce::ValueTree& parent, int oldIndex, int newIndex) override;

    std::atomic<bool> hasChanges { false };
};
