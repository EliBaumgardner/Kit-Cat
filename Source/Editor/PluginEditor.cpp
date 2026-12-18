#include "Editor/PluginEditor.h"
#include "Processor/PluginProcessor.h"

#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>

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
    configureInterface();

    const juce::Point<int> minimumWindowSize = (scaledView->minimumContentSize.toFloat() * scaledView->zoom).roundToInt();

    wireComponents();

    corpusLoader.addChangeListener(this);

    changeListenerCallback(&corpusLoader);

    workspace.addAndMakeVisible(corpusBar);
    workspace.addAndMakeVisible(parameterPanel);
    workspace.addAndMakeVisible(corpusMap);
    workspace.addAndMakeVisible(keyboardBar);
    addAndMakeVisible(*scaledView);

    setResizable(true, true);

    setSize(openingWidth, openingHeight);

    setResizeLimits(minimumWindowSize.x, minimumWindowSize.y, maximumWindowSide, maximumWindowSide);

    setWantsKeyboardFocus(true);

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

void KitCatAudioProcessorEditor::configureInterface()
{
    juce::PropertiesFile::Options interfaceSettingsOptions;

    const juce::String themeColourKey = ArsNovaUI::InterfaceIdentifiers::ThemeColour.toString();

    const int minimumContentWidth  = ArsNovaUI::Theme::windowGutter * 3 + ParameterPanel::minimumWidth + minimumMapWidth;
    const int minimumContentHeight = ArsNovaUI::Theme::windowGutter * 4 + ArsNovaUI::Theme::barHeight + KeyboardBar::defaultHeight + minimumMapHeight;

    interfaceSettingsOptions.applicationName     = "Interface";
    interfaceSettingsOptions.filenameSuffix      = ".settings";
    interfaceSettingsOptions.folderName          = JucePlugin_Name;
    interfaceSettingsOptions.osxLibrarySubFolder = "Application Support";

    interfaceSettings = std::make_unique<juce::PropertiesFile>(interfaceSettingsOptions);

    if (interfaceSettings->containsKey(themeColourKey)) {
        const juce::Colour themeColour = juce::Colour::fromString(interfaceSettings->getValue(themeColourKey));

        lookAndFeel.applyThemeColour(themeColour);
    }

    setLookAndFeel(&lookAndFeel);

    scaledView = std::make_unique<ArsNovaUI::ScaledView>(workspace, *interfaceSettings);

    scaledView->minimumContentSize = { minimumContentWidth, minimumContentHeight };
    scaledView->onZoomChanged      = [this] { applyZoom(); };
    settingsLauncher.openingScale  = ArsNovaUI::SettingsMenu::openingScale;
}

void KitCatAudioProcessorEditor::wireComponents()
{
    wireCorpusBar();
    wireKeyboardBar();

    corpusMap.onSlicePicked   = [this](int sliceIndex) { (void) slicePlayer.commands.push({ SlicePlayer::CommandKind::Play, sliceIndex }); };
    corpusMap.onSliceSelected = [this](int sliceIndex) { apply(mappingSession.sliceSelected(sliceIndex)); };

    noteMappings.onChanged = [this] { showMappings(); };

    parameterPanel.resizer.onWidthDragged = [this](int newWidth) {
        panelWidth = newWidth;

        resized();
    };
}

void KitCatAudioProcessorEditor::wireCorpusBar()
{
    corpusBar.onLoad         = [this] { chooseCorpus(); };
    corpusBar.onSaveAnalysis = [this] { chooseAnalysisToSave(); };
    corpusBar.onLoadAnalysis = [this] { chooseAnalysisToLoad(); };

    corpusBar.onAnalyse = [this] {
        const juce::File corpusPath = juce::File::createFileWithoutCheckingPath(settings[StateIdentifiers::CorpusPath].toString());

        corpusLoader.analyse(corpusPath);
    };

    corpusBar.onSettings = [this] {
        settingsLauncher.show(corpusBar, [this] {
            std::unique_ptr<ArsNovaUI::SettingsMenu> content = std::make_unique<ArsNovaUI::SettingsMenu>(lookAndFeel, *scaledView, colourPresets, undoManager);

            const juce::Point<int> size = content->narrowestSize();

            content->setSize(size.x, size.y);

            return content;
        });
    };
}

void KitCatAudioProcessorEditor::wireKeyboardBar()
{
    keyboardBar.onKeyPressed      = [this](int noteNumber, KeyboardBar::KeyGesture gesture) { apply(mappingSession.keyPressed(noteNumber, gesture)); };
    keyboardBar.onKeyRightClicked = [this](int noteNumber) { apply(mappingSession.keyRightClicked(noteNumber)); };
    keyboardBar.onUnmapClicked    = [this] { apply(mappingSession.unmapSelection()); };
    keyboardBar.onClearAllClicked = [this] { apply(mappingSession.clearAll()); };

    keyboardBar.onLearnClicked = [this] {
        const bool learnEnabled = ! noteMappings.isLearnEnabled();

        noteMappings.setLearnEnabled(learnEnabled);

        keyboardBar.learnButton->setSelected(learnEnabled);
    };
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

void KitCatAudioProcessorEditor::applyZoom()
{
    juce::Component* const               window  = getTopLevelComponent();
    const juce::Displays::Display* const display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());

    const juce::Point<int> minimumWindowSize = (scaledView->minimumContentSize.toFloat() * scaledView->zoom).roundToInt();

    const bool standalone = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;

    setResizeLimits(minimumWindowSize.x, minimumWindowSize.y, maximumWindowSide, maximumWindowSide);

    resized();

    if (standalone && display != nullptr) {
        window->setBounds(window->getBounds().constrainedWithin(display->userArea));
    }
}

void KitCatAudioProcessorEditor::showCorpus()
{
    const std::shared_ptr<const CorpusAnalysis::Result>& corpus = corpusPublisher.published;

    CorpusMap::MapState mapState = CorpusMap::MapState::Playable;

    int sliceCount = 0;

    if (corpusLoader.state == CorpusLoader::AnalysisState::Analysing) {
        mapState = CorpusMap::MapState::Frozen;
    }

    if (corpus != nullptr) {
        sliceCount = static_cast<int>(corpus->slices.size());
    }

    corpusBar.statusLabel.setText(corpusLoader.statusText, juce::dontSendNotification);

    corpusMap.showCorpus(corpus, mapState);

    mappingSession.corpusChanged(sliceCount);

    corpusMap.showSelection(mappingSession.selectedSlice);

    showMappings();
}

void KitCatAudioProcessorEditor::apply(const MappingSession::Result& result)
{
    if (result.outcome != MappingSession::Outcome::None) {
        keyboardBar.statusLabel.setText(MappingSession::describe(result), juce::dontSendNotification);
    }

    if (result.playSlice >= 0) {
        (void) slicePlayer.commands.push({ SlicePlayer::CommandKind::Play, result.playSlice });
    }

    if (result.flashSlice >= 0) {
        corpusMap.flashSlice(result.flashSlice);
    }

    keyboardBar.showSelection(mappingSession.selectedKey);
    corpusMap.showSelection(mappingSession.selectedSlice);

    keyboardBar.unmapButton->setEnabled(mappingSession.canUnmap());
}

void KitCatAudioProcessorEditor::showMappings()
{
    keyboardBar.pianoKeyboard.clearAllMappings();

    for (int note = 0; note < NoteMappings::noteCount; ++note) {
        const int sliceIndex = noteMappings.sliceFor(note);

        juce::Colour markerColour = corpusMap.sliceColour(sliceIndex);

        if (markerColour.isTransparent()) {
            markerColour = lookAndFeel.mutedTextColour;
        }

        if (sliceIndex >= 0) {
            keyboardBar.pianoKeyboard.setKeyMapped(note, true, markerColour);
        }
    }

    keyboardBar.unmapButton->setEnabled(mappingSession.canUnmap());
    keyboardBar.learnButton->setSelected(noteMappings.isLearnEnabled());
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

void KitCatAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    juce::ignoreUnused(source);

    showCorpus();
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

    if (audioUIBridge.midiNotes.takeDroppedCount() > 0) {
        keyboardBar.pianoKeyboard.clearAllPressedKeys();
    }

    audioUIBridge.midiNotes.drain([this](const AudioUIBridge::MidiNoteEvent& event) {
        const bool noteOn = event.kind == AudioUIBridge::NoteKind::NoteOn;

        keyboardBar.pianoKeyboard.setKeyPressed(event.noteNumber, noteOn);

        if (noteOn) {
            apply(mappingSession.noteReceived(event.noteNumber));
        }
    });

    corpusMap.updateFlashes();
}
