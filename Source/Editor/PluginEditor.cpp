#include "Editor/PluginEditor.h"
#include "Processor/PluginProcessor.h"

#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>

// Declared by KitCatAudioProcessor and defined here, so the processor's folder never includes the
// editor's.
juce::AudioProcessorEditor* KitCatAudioProcessor::createEditor()
{
    return new KitCatAudioProcessorEditor(*this);
}

KitCatAudioProcessorEditor::KitCatAudioProcessorEditor(KitCatAudioProcessor& processorToUse)
    : AudioProcessorEditor(processorToUse),
      audioUIBridge       (processorToUse.audioUIBridge),
      corpusPublisher     (processorToUse.corpusPublisher),
      slicePlayer         (processorToUse.slicePlayer),
      corpusLoader        (processorToUse.corpusLoader),
      noteMappings        (processorToUse.noteMappings),
      undoManager         (processorToUse.undoManager),
      settings            (processorToUse.settings),
      colourPresets       (processorToUse.colourPresets),
      parameterPanel      (processorToUse.settings, processorToUse.undoManager),
      mappingSession      (processorToUse.noteMappings, processorToUse.undoManager)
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

    const int minimumWindowWidth  = juce::roundToInt(scaledView->minimumContentSize.x * scaledView->zoom);
    const int minimumWindowHeight = juce::roundToInt(scaledView->minimumContentSize.y * scaledView->zoom);

    scaledView->onZoomChanged     = [this] { applyZoom(); };
    settingsLauncher.openingScale = ArsNovaUI::SettingsMenu::openingScale;

    corpusBar.onLoad         = [this] { chooseCorpus(); };
    corpusBar.onAnalyse      = [this] { corpusLoader.analyse(); };
    corpusBar.onSaveAnalysis = [this] { chooseAnalysisToSave(); };
    corpusBar.onLoadAnalysis = [this] { chooseAnalysisToLoad(); };
    corpusBar.onSettings     = [this] { openSettings(); };

    corpusMap.onSlicePicked   = [this](int sliceIndex) { slicePlayer.push({ SlicePlayer::CommandKind::Play, sliceIndex }); };
    corpusMap.onSliceSelected = [this](int sliceIndex) { apply(mappingSession.sliceSelected(sliceIndex)); };

    keyboardBar.onKeyPressed      = [this](int noteNumber, bool dragged) { apply(mappingSession.keyPressed(noteNumber, dragged)); };
    keyboardBar.onKeyRightClicked = [this](int noteNumber) { apply(mappingSession.keyRightClicked(noteNumber)); };
    keyboardBar.onUnmapClicked    = [this] { apply(mappingSession.unmapSelection()); };
    keyboardBar.onClearAllClicked = [this] { apply(mappingSession.clearAll()); };
    keyboardBar.onLearnClicked    = [this] {
        noteMappings.setLearnEnabled(! noteMappings.isLearnEnabled());

        keyboardBar.setLearnShown(noteMappings.isLearnEnabled());
    };

    noteMappings.onChanged = [this] { showMappings(); };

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

    setResizeLimits(minimumWindowWidth, minimumWindowHeight, maximumWindowSide, maximumWindowSide);

    setWantsKeyboardFocus(true);

    keyboardBar.setLearnShown(noteMappings.isLearnEnabled());

    startTimerHz(timerHz);
}

KitCatAudioProcessorEditor::~KitCatAudioProcessorEditor()
{
    stopTimer();

    noteMappings.onChanged = nullptr;

    corpusLoader.removeChangeListener(this);

    setLookAndFeel(nullptr);
}

void KitCatAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(lookAndFeel.windowColour);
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

        corpusLoader.analyse(chooser.getResult());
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

void KitCatAudioProcessorEditor::openSettings()
{
    settingsLauncher.show(corpusBar, [this] {
        std::unique_ptr<ArsNovaUI::SettingsMenu> content = std::make_unique<ArsNovaUI::SettingsMenu>(lookAndFeel, *scaledView, colourPresets, undoManager);

        const juce::Point<int> size = content->narrowestSize();

        content->setSize(size.x, size.y);

        return content;
    });
}

void KitCatAudioProcessorEditor::applyZoom()
{
    juce::Component* const               window  = getTopLevelComponent();
    const juce::Displays::Display* const display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());

    const juce::Point<int> minimumSize = scaledView->minimumContentSize;

    const int minimumWindowWidth  = juce::roundToInt(minimumSize.x * scaledView->zoom);
    const int minimumWindowHeight = juce::roundToInt(minimumSize.y * scaledView->zoom);

    setResizeLimits(minimumWindowWidth, minimumWindowHeight, maximumWindowSide, maximumWindowSide);

    resized();

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone && display != nullptr) {
        window->setBounds(window->getBounds().constrainedWithin(display->userArea));
    }
}

void KitCatAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    juce::ignoreUnused(source);

    showCorpus();
}

void KitCatAudioProcessorEditor::showCorpus()
{
    const std::shared_ptr<const CorpusAnalysis::Result>& corpus = corpusPublisher.published();

    const bool analysing = corpusLoader.getState() == CorpusLoader::AnalysisState::Analysing;

    corpusBar.statusLabel.setText(corpusLoader.getStatusText(), juce::dontSendNotification);

    corpusMap.setCorpus(corpus);
    corpusMap.setState(analysing ? CorpusMap::MapState::Frozen : CorpusMap::MapState::Playable);

    mappingSession.corpusChanged(corpus != nullptr ? static_cast<int>(corpus->slices.size()) : 0);

    corpusMap.setSelectedSlice(mappingSession.selectedSlice());

    showMappings();
}

void KitCatAudioProcessorEditor::apply(const MappingSession::Result& result)
{
    if (result.outcome != MappingSession::Outcome::None) {
        keyboardBar.setStatus(MappingSession::describe(result));
    }

    if (result.playSlice >= 0) {
        (void) slicePlayer.push({ SlicePlayer::CommandKind::Play, result.playSlice });
    }

    if (result.flashSlice >= 0) {
        corpusMap.flashSlice(result.flashSlice);
    }

    keyboardBar.showSelection(mappingSession.selectedKey());
    corpusMap.setSelectedSlice(mappingSession.selectedSlice());

    keyboardBar.setUnmapEnabled(mappingSession.canUnmap());
}

void KitCatAudioProcessorEditor::showMappings()
{
    keyboardBar.clearMappedKeys();

    for (int note = 0; note < NoteMappings::noteCount; ++note) {
        const int sliceIndex = noteMappings.sliceFor(note);

        if (sliceIndex >= 0) {
            const juce::Colour colour = corpusMap.sliceColour(sliceIndex);

            // A mapping to a slice the corpus does not have keeps a marker, in the muted text colour.
            keyboardBar.showMappedKey(note, colour.isTransparent() ? lookAndFeel.mutedTextColour : colour);
        }
    }

    keyboardBar.setUnmapEnabled(mappingSession.canUnmap());
    keyboardBar.setLearnShown(noteMappings.isLearnEnabled());
}

bool KitCatAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    const bool command = key.getModifiers().isCommandDown();
    const bool isZ     = key.getKeyCode() == 'Z' || key.getKeyCode() == 'z';

    if (command && isZ && key.getModifiers().isShiftDown()) {
        return undoManager.redo();
    }

    if (command && isZ) {
        return undoManager.undo();
    }

    return false;
}

void KitCatAudioProcessorEditor::timerCallback()
{
    (void) audioUIBridge.flashes.takeDroppedCount();
    (void) audioUIBridge.pucks.takeDroppedCount();

    audioUIBridge.flashes.drain([this](const AudioUIBridge::SliceFlash& flash) {
        corpusMap.flashSlice(flash.sliceIndex);
    });

    audioUIBridge.pucks.drain([this](const AudioUIBridge::LivePuck& puck) {
        corpusMap.setLivePuck(puck.position, puck.rms, puck.active);
    });

    // A dropped note-off would leave its key lit, so after any drop every key is released first.
    if (audioUIBridge.midiNotes.takeDroppedCount() > 0) {
        keyboardBar.releaseAllNotes();
    }

    audioUIBridge.midiNotes.drain([this](const AudioUIBridge::MidiNoteEvent& event) {
        keyboardBar.showNotePressed(event.noteNumber, event.isNoteOn);

        if (event.isNoteOn) {
            apply(mappingSession.noteReceived(event.noteNumber));
        }
    });

    corpusMap.updateFlashes();
}
