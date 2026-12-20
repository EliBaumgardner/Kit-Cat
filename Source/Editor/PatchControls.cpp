module KitCat.Editor;

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import std;

PatchControls::PatchControls(KitCatAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder)
    : processor  (processor),
      patch      (patch),
      patchFolder(patchFolder),
      nameEditor (nameUndoManager)
{
    configureComponents();

    addAndMakeVisible(nameEditor);
    addAndMakeVisible(saveButton);
    addAndMakeVisible(openButton);

    nameEditor.bindEditor(patch, StateIdentifiers::PatchName);
    saveButton.setEnabled(processor.patchFiles.unsavedChanges.hasChanges.load());

    processor.patchFiles.unsavedChanges.addChangeListener(this);
}

void PatchControls::configureComponents()
{
    nameEditor.setFormat(std::make_unique<ArsNovaUI::TextFormat>(ArsNovaUI::TextFormat::labelTextLength, ArsNovaUI::TextFormat::labelCharacters));
    nameEditor.setJustification(juce::Justification::centred);

    nameEditor.fontStyle = ArsNovaUI::Theme::FontStyle::Regular;
    openButton.icon      = &ArsNovaUI::IconLibrary::get().chevronDown;
    saveButton.icon      = &ArsNovaUI::IconLibrary::get().save;

    nameEditor.onEditFinished = [this]() { renamePatch(); };
    saveButton.onClick        = [this]() { savePatch(nullptr); };
    openButton.onClick        = [this]() { showPatchMenu(); };

    nameEditor.setTooltip("Rename the patch");
    saveButton.setTooltip("Save the patch");
    openButton.setTooltip("Open a saved patch");
}

PatchControls::~PatchControls()
{
    processor.patchFiles.unsavedChanges.removeChangeListener(this);
}

void PatchControls::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const float separatorX     = saveButton.getX() - separatorGap * 0.5f - ArsNovaUI::Theme::borderThickness * 0.5f;
    const float separatorInset = saveButton.getHeight() * separatorInsetRatio;

    const auto separator = saveButton.getBounds().toFloat().reduced(0.0f, separatorInset).withX(separatorX).withWidth(ArsNovaUI::Theme::borderThickness);

    graphics.setColour(lookAndFeel.borderColour);
    graphics.fillRect(separator);
}

void PatchControls::resized()
{
    const int contentInset = juce::roundToInt(getHeight() * ArsNovaUI::Theme::contentInsetRatio);

    auto contentBounds = getLocalBounds().reduced(contentInset);

    const int buttonWidth = juce::roundToInt(contentBounds.getHeight() * ArsNovaUI::Theme::buttonAspectRatio);

    saveButton.setBounds(contentBounds.removeFromRight(buttonWidth));

    contentBounds.removeFromRight(separatorGap);

    openButton.setBounds(contentBounds.removeFromRight(buttonWidth));
    nameEditor.setBounds(contentBounds);
}

int PatchControls::idealWidth(int height) const
{
    const int inset       = juce::roundToInt(height * ArsNovaUI::Theme::contentInsetRatio);
    const int buttonWidth = juce::roundToInt((height - inset * 2) * ArsNovaUI::Theme::buttonAspectRatio);

    const juce::String sampleName = "Untitled" + juce::String::repeatedString("0", nameExtraCharacterCount);
    const juce::Font   nameFont   = ArsNovaUI::CustomLookAndFeel::get(*this).font(nameEditor.fontStyle, nameEditor.fontHeight);

    const int nameWidth = juce::GlyphArrangement::getStringWidthInt(nameFont, sampleName);

    return inset * 2 + nameWidth + buttonWidth * 2 + separatorGap;
}

void PatchControls::leavePatch(std::function<void()> proceed)
{
    const juce::String patchName = patch[StateIdentifiers::PatchName].toString();

    const bool hasChanges = processor.patchFiles.unsavedChanges.hasChanges.load();

    const juce::Component::SafePointer<PatchControls> safeThis(this);

    ArsNovaUI::Dialog dialog;

    if (! hasChanges) {
        proceed();

        return;
    }

    dialog.title   = "Unsaved changes";
    dialog.message = "Save the changes to " + patchName + " before leaving it?";

    dialog.addButton("Save", [safeThis, proceed]() {
        if (safeThis != nullptr) {
            safeThis->savePatch(proceed);
        }
    });

    dialog.addButton("Don't save", [safeThis, proceed]() {
        if (safeThis != nullptr) {
            proceed();
        }
    });

    dialog.addButton("Save as", [safeThis, proceed]() {
        if (safeThis != nullptr) {
            safeThis->saveAs(proceed);
        }
    });

    dialog.show(*this);
}

void PatchControls::showPatchMenu()
{
    const juce::String openPath = patch[StateIdentifiers::PatchFile].toString();

    const juce::File openFile(openPath);

    const int anchorHeight = getHeight() + menuGap;
    const juce::Rectangle<int> chevronColumn = openButton.getBounds().withY(0).withHeight(anchorHeight);

    ArsNovaUI::ContextMenu menu;

    if (openFile.existsAsFile()) {
        processor.patchFiles.recentPatches.record(openFile);
    }

    const juce::Array<juce::File> recentFiles = processor.patchFiles.recentPatches.files();

    for (const juce::File& recentFile : recentFiles) {
        const juce::String recentName = recentFile.getFileNameWithoutExtension();

        const bool isOpen = recentFile == openFile;

        menu.addItem(recentName, ArsNovaUI::ContextMenu::ItemKind::Toggle, [this, recentFile]() { openPatch(recentFile); }, true, isOpen);
    }

    if (! recentFiles.isEmpty()) {
        menu.addSeparator();
    }

    menu.addItem("open from finder...", ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { chooseFileToOpen(); });
    menu.addItem("save as...",          ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { saveAs(nullptr); });
    menu.addItem("new patch",           ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { leavePatch([this]() { createUntitledPatch(); }); });

    menu.placement = ArsNovaUI::ContextMenu::Placement::BelowAnchorRightAligned;
    menu.anchor    = chevronColumn;

    menu.onDismissed = [this]() {
        openButton.state.isDown = false;

        openButton.repaint();
    };

    openButton.state.isDown = true;

    openButton.repaint();

    menu.show(*this);
}

void PatchControls::chooseFileToOpen()
{
    const int chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser = std::make_unique<juce::FileChooser>("Open patch", patchFolder, juce::String("*") + PatchFiles::patchExtension);

    fileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser) {
        const juce::File chosen = chooser.getResult();

        openPatch(chosen);
    });
}

void PatchControls::createUntitledPatch()
{
    const juce::File untitledPatch = processor.patchFiles.claimUntitledPatch();

    const juce::String untitledName = untitledPatch.getFileNameWithoutExtension();
    const juce::String untitledPath = untitledPatch.getFullPathName();

    patch.setProperty(StateIdentifiers::PatchName, untitledName, nullptr);
    patch.setProperty(StateIdentifiers::PatchFile, untitledPath, nullptr);

    resetPatch();
}

bool PatchControls::savePatch(std::function<void()> proceed)
{
    const bool saved = processor.savePatchFile();

    if (! saved) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not save patch", "The patch file could not be written.");

        return false;
    }

    if (proceed) {
        proceed();
    }

    return true;
}

void PatchControls::saveAs(std::function<void()> proceed)
{
    const juce::String currentPath = patch[StateIdentifiers::PatchFile].toString();

    const juce::File currentFile(currentPath);

    const int chooserFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;

    fileChooser = std::make_unique<juce::FileChooser>("Save patch as", currentFile, juce::String("*") + PatchFiles::patchExtension);

    fileChooser->launchAsync(chooserFlags, [this, proceed](const juce::FileChooser& chooser) {
        const juce::File chosen = chooser.getResult();

        if (chosen == juce::File()) {
            return;
        }

        const juce::File savedFile = chosen.withFileExtension(PatchFiles::patchExtension);

        const juce::String savedName    = savedFile.getFileNameWithoutExtension();
        const juce::String savedPath    = savedFile.getFullPathName();
        const juce::String previousName = patch[StateIdentifiers::PatchName].toString();
        const juce::String previousPath = patch[StateIdentifiers::PatchFile].toString();

        patch.setProperty(StateIdentifiers::PatchName, savedName, nullptr);
        patch.setProperty(StateIdentifiers::PatchFile, savedPath, nullptr);

        if (! savePatch(proceed)) {
            patch.setProperty(StateIdentifiers::PatchName, previousName, nullptr);
            patch.setProperty(StateIdentifiers::PatchFile, previousPath, nullptr);
        }
    });
}

void PatchControls::openPatch(const juce::File& chosen)
{
    if (chosen == juce::File()) {
        return;
    }

    leavePatch([this, chosen]() { loadPatch(chosen); });
}

void PatchControls::loadPatch(const juce::File& chosen)
{
    juce::MemoryBlock incomingState;

    if (! chosen.loadFileAsData(incomingState)) {
        return;
    }

    const juce::String loadError = processor.loadPatchData(incomingState);

    if (loadError.isNotEmpty()) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not open patch", loadError);

        return;
    }

    const juce::String chosenName = chosen.getFileNameWithoutExtension();
    const juce::String chosenPath = chosen.getFullPathName();

    patch.setProperty(StateIdentifiers::PatchName, chosenName, nullptr);
    patch.setProperty(StateIdentifiers::PatchFile, chosenPath, nullptr);

    processor.patchFiles.recentPatches.record(chosen);
}

void PatchControls::renamePatch()
{
    const juce::String currentPath = patch[StateIdentifiers::PatchFile].toString();
    const juce::String requested   = juce::File::createLegalFileName(patch[StateIdentifiers::PatchName].toString()).trim();

    const juce::File current = juce::File(currentPath);

    juce::File renamed = current.getSiblingFile(requested + PatchFiles::patchExtension);

    if (requested.isEmpty() || renamed.getParentDirectory() != current.getParentDirectory() || current.isSymbolicLink()) {
        renamed = current;
    }
    else if (renamed.exists() && renamed != current) {
        renamed = current.getParentDirectory().getNonexistentChildFile(requested, PatchFiles::patchExtension, true);
    }

    if (current.existsAsFile() && ! current.moveFileTo(renamed)) {
        renamed = current;
    }

    const juce::String renamedName = renamed.getFileNameWithoutExtension();
    const juce::String renamedPath = renamed.getFullPathName();

    patch.setProperty(StateIdentifiers::PatchName, renamedName, nullptr);
    patch.setProperty(StateIdentifiers::PatchFile, renamedPath, nullptr);
}

void PatchControls::resetPatch()
{
    const juce::String patchPath = patch[StateIdentifiers::PatchFile].toString();

    const juce::File patchFile(patchPath);

    processor.clearState();

    processor.patchFiles.unsavedChanges.setHasChanges(patchFile.existsAsFile());
}

void PatchControls::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const bool hasChanges = processor.patchFiles.unsavedChanges.hasChanges.load();

    saveButton.setEnabled(hasChanges);
}
