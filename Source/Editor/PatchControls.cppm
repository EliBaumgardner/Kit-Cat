export module KitCat.Editor:PatchControls;

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import std;

/*
    PatchControls lets the user name, save and switch patches from CorpusBar, as SequenceTree's do
    from its title bar. A patch is a file holding a Kit-Cat state: the analysis, the note mappings
    and the settings. KitCatAudioProcessor performs the file operations.

    PatchControls::leavePatch checks for unsaved edits before switching documents. Dismissing the
    save prompt keeps the current patch open.
*/

export class PatchControls : public juce::Component, private juce::ChangeListener
{
public:
    void configureComponents();

    PatchControls(KitCatAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder);
    ~PatchControls() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int idealWidth(int height) const;

    void leavePatch(std::function<void()> proceed);

private:

    void showPatchMenu       ();
    void chooseFileToOpen    ();
    void createUntitledPatch ();

    bool savePatch(std::function<void()> proceed);

    void saveAs   (std::function<void()> proceed);
    void openPatch(const juce::File& chosen);
    void loadPatch(const juce::File& chosen);

    void renamePatch();
    void resetPatch ();

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    static constexpr int nameExtraCharacterCount = 5;
    static constexpr int separatorGap            = 7;
    static constexpr int menuGap                 = 2;

    static constexpr float separatorInsetRatio = 0.2f;

    KitCatAudioProcessor& processor;

    juce::ValueTree       patch;
    juce::File            patchFolder;
    juce::UndoManager     nameUndoManager;

    ArsNovaUI::ValueEditor nameEditor;

    ArsNovaUI::IconButton saveButton;
    ArsNovaUI::IconButton openButton;

    std::unique_ptr<juce::FileChooser> fileChooser;
};
