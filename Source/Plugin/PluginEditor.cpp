#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"

#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>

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
      noteMapper          (processorToUse.noteMappings, keyboardBar, corpusMap, slicePlayer)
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
    corpusMap.onSliceSelected = [this](int sliceIndex) { noteMapper.sliceSelected(sliceIndex); };

    keyboardBar.pianoKeyboard.onNoteClicked      = [this](int noteNumber) { noteMapper.keyClicked(noteNumber); };
    keyboardBar.pianoKeyboard.onNoteRightClicked = [this](int noteNumber) { noteMapper.keyRightClicked(noteNumber); };
    keyboardBar.onUnmapClicked                   = [this] { noteMapper.unmapSelection(); };
    keyboardBar.onClearAllClicked                = [this] { noteMapper.clearAll(); };
    noteMappings.onChanged                       = [this] { noteMapper.showMappings(); };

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

    startTimerHz(60);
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

    corpusBar.statusLabel.setText(corpusLoader.statusText, juce::dontSendNotification);

    corpusMap.corpus = corpusPublisher.publishedCorpus;
    corpusMap.state  = CorpusMap::MapState::Playable;

    if (corpusLoader.state == CorpusLoader::AnalysisState::Analysing) {
        corpusMap.state = CorpusMap::MapState::Frozen;
    }

    corpusMap.repaint();

    noteMapper.showMappings();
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
        keyboardBar.pianoKeyboard.setKeyPressed(event.noteNumber, event.isNoteOn);

        if (event.isNoteOn) {
            noteMapper.noteReceived(event.noteNumber);
        }
    });

    corpusMap.updateFlashes();
}
