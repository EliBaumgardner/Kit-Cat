export module KitCat.Processor:PatchFiles;

import "Libraries/JuceProcessor.h";
import std;

import :RecentPatches;
import :StateIdentifiers;
import :UnsavedChanges;

/*
    PatchFiles names the patch file the processor's state belongs to. A patch is a file holding a
    saved state: the analysis, the note mappings and every setting, as getStateInformation gives
    it. patch holds the PatchName and PatchFile shown and used by PatchControls, and is saved with
    the state.

    A new processor starts as an untitled patch in patchFolder. claimUntitledPatch picks the first
    Untitled name that no file and no other open instance uses, so two instances never save over
    each other. restore keeps a saved PatchFile only when it is a patch file in patchFolder that no
    other instance has open, and claims a new untitled patch otherwise.

    musicFolder and applicationSupport are static so the tests can point them at a temporary folder
    before any processor is made.
*/

export class PatchFiles : private juce::ValueTree::Listener
{
public:
    PatchFiles();
    ~PatchFiles() override;

    [[nodiscard]] juce::File claimUntitledPatch() const;

    void restore            (const juce::ValueTree& restoredPatch);
    void startUntitledPatch ();

    static juce::File musicFolder;
    static juce::File applicationSupport;

    static constexpr const char* patchExtension = ".kitcat";

    RecentPatches  recentPatches;
    UnsavedChanges unsavedChanges;

    juce::ValueTree patch { StateIdentifiers::Patch };

    juce::File patchFolder { musicFolder.getChildFile(JucePlugin_Name).getChildFile("Patches") };

private:
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    static juce::CriticalSection claimLock;

    static std::map<const PatchFiles*, juce::File> destinations;
};
