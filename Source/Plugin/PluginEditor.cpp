#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"

#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>

KitCatAudioProcessorEditor::KitCatAudioProcessorEditor(KitCatAudioProcessor& processorToUse)
    : AudioProcessorEditor(processorToUse),
      audioProcessor(processorToUse),
      audioUIBridge(processorToUse.audioUIBridge),
      corpusPublisher(processorToUse.corpusPublisher),
      slicePlayer(processorToUse.slicePlayer),
      corpusLoader(processorToUse.corpusLoader),
      undoManager(processorToUse.undoManager),
      settings(processorToUse.settings),
      colourPresets(processorToUse.colourPresets),
      parameterPanel(processorToUse.settings, processorToUse.undoManager)
{
    juce::PropertiesFile::Options interfaceSettingsOptions;

    interfaceSettingsOptions.applicationName     = "Interface";
    interfaceSettingsOptions.filenameSuffix      = ".settings";
    interfaceSettingsOptions.folderName          = JucePlugin_Name;
    interfaceSettingsOptions.osxLibrarySubFolder = "Application Support";

    interfaceSettings = std::make_unique<juce::PropertiesFile>(interfaceSettingsOptions);

    if (interfaceSettings->containsKey(ArsNovaUI::InterfaceIdentifiers::ThemeColour.toString())) {
        lookAndFeel.applyThemeColour(juce::Colour::fromString(interfaceSettings->getValue(ArsNovaUI::InterfaceIdentifiers::ThemeColour.toString())));
    }

    setLookAndFeel(&lookAndFeel);

    scaledView = std::make_unique<ArsNovaUI::ScaledView>(workspace, *interfaceSettings);

    scaledView->minimumContentSize = { ArsNovaUI::Theme::windowGutter * 3 + ParameterPanel::minimumWidth + minimumMapWidth,
                                       ArsNovaUI::Theme::windowGutter * 4 + ArsNovaUI::Theme::barHeight + KeyboardBar::defaultHeight + minimumMapHeight };
    settingsLauncher.openingScale  = ArsNovaUI::SettingsMenu::openingScale;

    settings.addListener(this);

    corpusBar.onLoad         = [this] { chooseCorpus(); };
    corpusBar.onAnalyse      = [this] { corpusLoader.analyse(); };
    corpusBar.onSaveAnalysis = [this] { chooseAnalysisToSave(); };
    corpusBar.onLoadAnalysis = [this] { chooseAnalysisToLoad(); };

    corpusBar.onSettings = [this] {
        settingsLauncher.show(corpusBar, [this] {
            std::unique_ptr<ArsNovaUI::SettingsMenu> content = std::make_unique<ArsNovaUI::SettingsMenu>(lookAndFeel, *scaledView, colourPresets, undoManager);

            const juce::Point<int> size = content->narrowestSize();

            content->setSize(size.x, size.y);

            return content;
        });
    };

    scaledView->onZoomChanged = [this] {
        const juce::Point<int> minimumSize = scaledView->minimumContentSize;

        juce::Component* const               window  = getTopLevelComponent();
        const juce::Displays::Display* const display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());

        setResizeLimits(juce::roundToInt(minimumSize.x * scaledView->zoom), juce::roundToInt(minimumSize.y * scaledView->zoom), maximumWindowSide, maximumWindowSide);

        resized();

        if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone && display != nullptr) {
            window->setBounds(window->getBounds().constrainedWithin(display->userArea));
        }
    };

    corpusMap.onSlicePicked   = [this](int sliceIndex) { slicePlayer.push({ SlicePlayer::CommandKind::Play, sliceIndex }); };
    corpusMap.onSliceSelected = [this](int sliceIndex) { handleSliceSelected(sliceIndex); };

    keyboardBar.onNoteClicked = [this](int noteNumber) { handleKeyClicked(noteNumber); };
    keyboardBar.onNoteRightClicked = [this](int noteNumber) {
        if (audioProcessor.getNoteMapping(noteNumber) >= 0) {
            audioProcessor.clearNoteMapping(noteNumber, &undoManager);
            keyboardBar.setKeyMapped(noteNumber, false);
            keyboardBar.setPrompt("Unmapped " + ArsNovaUI::PianoKeyboard::getNoteName(noteNumber));
            keyboardBar.setUnmapEnabled(false);
        }
    };
    keyboardBar.onUnmapClicked    = [this] { handleUnmapClicked(); };
    keyboardBar.onClearAllClicked = [this] { handleClearAllClicked(); };

    parameterPanel.resizer.onWidthDragged = [this](int newWidth) {
        panelWidth = newWidth;

        resized();
    };

    corpusLoader.addChangeListener(this);

    changeListenerCallback(&corpusLoader);

    workspace.addAndMakeVisible(corpusBar);
    workspace.addAndMakeVisible(parameterPanel);
    workspace.addAndMakeVisible(corpusMap);
    workspace.addAndMakeVisible(keyboardBar);

    addAndMakeVisible(*scaledView);

    setResizable(true, true);
    setSize(openingWidth, openingHeight);
    setResizeLimits(juce::roundToInt(scaledView->minimumContentSize.x * scaledView->zoom), juce::roundToInt(scaledView->minimumContentSize.y * scaledView->zoom), maximumWindowSide, maximumWindowSide);
    syncMidiMappingsToKeyboard();
    startTimerHz(60);
}

KitCatAudioProcessorEditor::~KitCatAudioProcessorEditor()
{
    stopTimer();

    settings.removeListener(this);
    corpusLoader.removeChangeListener(this);

    setLookAndFeel(nullptr);
}

void KitCatAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(lookAndFeel.windowColour);
}

void KitCatAudioProcessorEditor::resized()
{
    scaledView->setBounds(getLocalBounds());

    juce::Rectangle<int> bounds = workspace.getLocalBounds().reduced(ArsNovaUI::Theme::windowGutter);

    const int widestPanel = juce::jmax(ParameterPanel::minimumWidth, juce::jmin(ParameterPanel::maximumWidth, bounds.getWidth() - ArsNovaUI::Theme::windowGutter - minimumMapWidth));

    panelWidth           = juce::jlimit(ParameterPanel::minimumWidth, widestPanel, panelWidth);
    corpusBar.panelWidth = panelWidth;

    corpusBar.resized();

    corpusBar.setBounds(bounds.removeFromTop(ArsNovaUI::Theme::barHeight));
    bounds.removeFromTop(ArsNovaUI::Theme::windowGutter);
    parameterPanel.setBounds(bounds.removeFromRight(panelWidth));
    bounds.removeFromRight(ArsNovaUI::Theme::windowGutter);

    keyboardBar.setBounds(bounds.removeFromBottom(KeyboardBar::defaultHeight));
    bounds.removeFromBottom(ArsNovaUI::Theme::windowGutter);
    corpusMap.setBounds(bounds);
}

void KitCatAudioProcessorEditor::chooseCorpus()
{
    const int flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories;

    fileChooser = std::make_unique<juce::FileChooser>("Choose a sample or a folder", juce::File(), CorpusAnalysis::audioFilePattern);

    fileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        if (chooser.getResult() == juce::File()) {
            return;
        }

        settings.setProperty(StateIdentifiers::CorpusPath, chooser.getResult().getFullPathName(), nullptr);

        corpusLoader.analyse();
    });
}

void KitCatAudioProcessorEditor::chooseAnalysisToSave()
{
    const int flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;

    fileChooser = std::make_unique<juce::FileChooser>("Save the analysis", juce::File(), CorpusAnalysis::analysisFilePattern);

    fileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        if (chooser.getResult() == juce::File()) {
            return;
        }

        corpusLoader.saveAnalysis(chooser.getResult().withFileExtension("json"));
    });
}

void KitCatAudioProcessorEditor::chooseAnalysisToLoad()
{
    const int flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser = std::make_unique<juce::FileChooser>("Load an analysis", juce::File(), CorpusAnalysis::analysisFilePattern);

    fileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        if (chooser.getResult() == juce::File()) {
            return;
        }

        corpusLoader.loadAnalysis(chooser.getResult());
    });
}

void KitCatAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    juce::ignoreUnused(source);

    corpusBar.statusLabel.setText(corpusLoader.statusText, juce::dontSendNotification);

    corpusMap.corpus = corpusPublisher.publishedCorpus;
    corpusMap.state  = CorpusMap::MapState::Playable;

    if (corpusLoader.state == CorpusLoader::AnalysisState::Analysing) {
        corpusMap.state = CorpusMap::MapState::Frozen;
    }

    corpusMap.repaint();
    syncMidiMappingsToKeyboard();
}

void KitCatAudioProcessorEditor::timerCallback()
{
    audioUIBridge.flashFifo.drain([this](const AudioUIBridge::SliceFlash& flash) {
        corpusMap.flashSlice(flash.sliceIndex);
    });

    audioUIBridge.puckFifo.drain([this](const AudioUIBridge::LivePuck& puck) {
        corpusMap.setLivePuck(puck.position, puck.rms, puck.active);
    });

    audioUIBridge.midiFifo.drain([this](const AudioUIBridge::MidiNoteEvent& event) {
        keyboardBar.setKeyPressed(event.noteNumber, event.isNoteOn);

        if (event.isNoteOn) {
            const int selectedSlice  = corpusMap.getSelectedSlice();
            const int currentMapping = audioProcessor.getNoteMapping(event.noteNumber);

            if (selectedSlice >= 0 && currentMapping != selectedSlice && keyboardBar.getSelectedKey() < 0) {
                audioProcessor.setNoteMapping(event.noteNumber, selectedSlice, &undoManager);
                keyboardBar.setKeyMapped(event.noteNumber, true, corpusMap.getSliceColour(selectedSlice));
                keyboardBar.setSelectedKey(event.noteNumber);
                keyboardBar.setPrompt("Mapped " + ArsNovaUI::PianoKeyboard::getNoteName(event.noteNumber) + " to Sample #" + juce::String(selectedSlice + 1));
                keyboardBar.setUnmapEnabled(true);
            } else if (currentMapping >= 0) {
                corpusMap.setSelectedSlice(currentMapping);
                keyboardBar.setSelectedKey(event.noteNumber);
                keyboardBar.setPrompt(ArsNovaUI::PianoKeyboard::getNoteName(event.noteNumber) + " -> Sample #" + juce::String(currentMapping + 1));
                keyboardBar.setUnmapEnabled(true);
            }
        }
    });

    corpusMap.updateFlashes();
}

void KitCatAudioProcessorEditor::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    if (property == StateIdentifiers::MidiMappings) {
        syncMidiMappingsToKeyboard();
    }
}

void KitCatAudioProcessorEditor::handleSliceSelected(int sliceIndex)
{
    if (sliceIndex < 0) {
        return;
    }

    const int selectedKey = keyboardBar.getSelectedKey();

    if (selectedKey >= 0) {
        audioProcessor.setNoteMapping(selectedKey, sliceIndex, &undoManager);
        const juce::Colour colour = corpusMap.getSliceColour(sliceIndex);
        keyboardBar.setKeyMapped(selectedKey, true, colour);
        keyboardBar.setPrompt("Mapped " + ArsNovaUI::PianoKeyboard::getNoteName(selectedKey) + " to Sample #" + juce::String(sliceIndex + 1));
        keyboardBar.setUnmapEnabled(true);
        slicePlayer.push({ SlicePlayer::CommandKind::Play, sliceIndex });
    } else {
        corpusMap.setSelectedSlice(sliceIndex);

        int mappedKey = -1;
        for (int note = 0; note < 128; ++note) {
            if (audioProcessor.getNoteMapping(note) == sliceIndex) {
                mappedKey = note;
                break;
            }
        }

        if (mappedKey >= 0) {
            keyboardBar.setSelectedKey(mappedKey);
            keyboardBar.setPrompt("Sample #" + juce::String(sliceIndex + 1) + " (mapped to " + ArsNovaUI::PianoKeyboard::getNoteName(mappedKey) + ")");
            keyboardBar.setUnmapEnabled(true);
        } else {
            keyboardBar.clearSelection();
            keyboardBar.setPrompt("Sample #" + juce::String(sliceIndex + 1) + " selected — Press a key to map");
            keyboardBar.setUnmapEnabled(false);
        }
    }
}

void KitCatAudioProcessorEditor::handleKeyClicked(int noteNumber)
{
    if (noteNumber < 0 || noteNumber >= 128) {
        return;
    }

    const int currentMappedSlice = audioProcessor.getNoteMapping(noteNumber);
    const int selectedSlice      = corpusMap.getSelectedSlice();

    if (selectedSlice >= 0 && (keyboardBar.getSelectedKey() < 0 || keyboardBar.getSelectedKey() != noteNumber)) {
        audioProcessor.setNoteMapping(noteNumber, selectedSlice, &undoManager);
        const juce::Colour colour = corpusMap.getSliceColour(selectedSlice);
        keyboardBar.setKeyMapped(noteNumber, true, colour);
        keyboardBar.setSelectedKey(noteNumber);
        keyboardBar.setPrompt("Mapped " + ArsNovaUI::PianoKeyboard::getNoteName(noteNumber) + " to Sample #" + juce::String(selectedSlice + 1));
        keyboardBar.setUnmapEnabled(true);
        slicePlayer.push({ SlicePlayer::CommandKind::Play, selectedSlice });
        return;
    }

    if (currentMappedSlice >= 0) {
        slicePlayer.push({ SlicePlayer::CommandKind::Play, currentMappedSlice });
        corpusMap.flashSlice(currentMappedSlice);
        corpusMap.setSelectedSlice(currentMappedSlice);
        keyboardBar.setSelectedKey(noteNumber);
        keyboardBar.setPrompt(ArsNovaUI::PianoKeyboard::getNoteName(noteNumber) + " -> Sample #" + juce::String(currentMappedSlice + 1));
        keyboardBar.setUnmapEnabled(true);
    } else {
        keyboardBar.setSelectedKey(noteNumber);
        keyboardBar.setPrompt(ArsNovaUI::PianoKeyboard::getNoteName(noteNumber) + " selected — Click a sample on the map to map");
        keyboardBar.setUnmapEnabled(false);
    }
}

void KitCatAudioProcessorEditor::handleUnmapClicked()
{
    const int selectedKey = keyboardBar.getSelectedKey();

    if (selectedKey >= 0) {
        audioProcessor.clearNoteMapping(selectedKey, &undoManager);
        keyboardBar.setKeyMapped(selectedKey, false);
        keyboardBar.setPrompt("Unmapped " + ArsNovaUI::PianoKeyboard::getNoteName(selectedKey));
        keyboardBar.setUnmapEnabled(false);
        return;
    }

    const int selectedSlice = corpusMap.getSelectedSlice();
    if (selectedSlice >= 0) {
        audioProcessor.clearSliceMappings(selectedSlice, &undoManager);
        syncMidiMappingsToKeyboard();
        keyboardBar.setPrompt("Unmapped Sample #" + juce::String(selectedSlice + 1));
        keyboardBar.setUnmapEnabled(false);
    }
}

void KitCatAudioProcessorEditor::handleClearAllClicked()
{
    audioProcessor.clearAllMappings(&undoManager);
    keyboardBar.clearAllMappings();
    keyboardBar.clearSelection();
    corpusMap.setSelectedSlice(-1);
    keyboardBar.setPrompt("All MIDI mappings cleared");
}

void KitCatAudioProcessorEditor::syncMidiMappingsToKeyboard()
{
    keyboardBar.clearAllMappings();

    for (int note = 0; note < 128; ++note) {
        const int sliceIndex = audioProcessor.getNoteMapping(note);

        if (sliceIndex >= 0) {
            juce::Colour colour;
            if (corpusMap.corpus != nullptr && sliceIndex < static_cast<int>(corpusMap.corpus->slices.size())) {
                colour = corpusMap.getSliceColour(sliceIndex);
            }
            keyboardBar.setKeyMapped(note, true, colour);
        }
    }

    const int selectedKey = keyboardBar.getSelectedKey();
    keyboardBar.setUnmapEnabled(selectedKey >= 0 && keyboardBar.isKeyMapped(selectedKey));
}
