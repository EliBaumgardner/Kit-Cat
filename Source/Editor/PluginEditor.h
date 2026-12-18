#pragma once

#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/Corpus/CorpusPublisher.h"
#include "Processor/Playback/SlicePlayer.h"
#include "Editor/CorpusMap.h"
#include "Editor/MappingSession.h"
#include "Processor/Corpus/CorpusLoader.h"
#include "Processor/Document/NoteMappings.h"
#include "Editor/ParameterPanel.h"
#include "Editor/CorpusBar.h"
#include "Editor/KeyboardBar.h"

#include <ArsNovaUI/PopupWindow.h>
#include <ArsNovaUI/ScaledView.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

/*
    The plugin's window: the corpus bar along the top, the map with the keyboard bar along its
    bottom, and the parameter panel on the right, whose width the user drags. It exists only while
    the window is open, and reaches the processor through references to the parts it uses, taken
    in its constructor.

    It connects the components to the processor. The corpus bar's buttons open file choosers and
    call CorpusLoader, or open ArsNovaUI's SettingsMenu; a slice picked on the map is pushed to
    SlicePlayer as Play. It owns a MappingSession, the rules of mapping notes to slices, and passes
    it the map's onSliceSelected, the keyboard's key presses and right-clicks, the keyboard bar's
    buttons and each MIDI note-on; apply shows what each call returns (the status text, the
    selected key and slice, Unmap enabled or not) and plays or flashes the slice it names.
    showMappings, which is NoteMappings::onChanged while the window is open, marks the mapped keys
    in their slices' colours. As a change listener on CorpusLoader it shows the status text, hands
    CorpusMap the published corpus, freezes the map while an analysis runs and tells the session
    how many slices the new corpus has. Its 60 Hz timer drains AudioUIBridge's flashes and pucks
    into CorpusMap and fades the flashes, and sends each MIDI note event to the keyboard's pressed
    keys. Cmd+Z and Cmd+Shift+Z undo and redo.

    Interface zoom and theme colour are saved in interfaceSettings, a file on this computer rather
    than in the project, and ScaledView scales the whole workspace by the zoom.
*/

class KitCatAudioProcessor;

class KitCatAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::ChangeListener,
                                   private juce::Timer
{
public:
    explicit KitCatAudioProcessorEditor(KitCatAudioProcessor& audioProcessor);
    ~KitCatAudioProcessorEditor() override;

    void paint   (juce::Graphics& graphics) override;
    void resized () override;

private:
    void configureInterface ();
    void wireComponents     ();
    void wireCorpusBar      ();
    void wireKeyboardBar    ();

    void chooseCorpus         ();
    void chooseAnalysisToSave ();
    void chooseAnalysisToLoad ();

    void applyZoom    ();
    void showCorpus   ();
    void apply        (const MappingSession::Result& result);
    void showMappings ();

    bool keyPressed (const juce::KeyPress& key) override;

    void changeListenerCallback (juce::ChangeBroadcaster* source) override;
    void timerCallback          () override;

    AudioUIBridge&     audioUIBridge;
    CorpusPublisher&   corpusPublisher;
    SlicePlayer&       slicePlayer;
    CorpusLoader&      corpusLoader;
    NoteMappings&      noteMappings;
    juce::UndoManager& undoManager;

    juce::ValueTree settings;
    juce::ValueTree colourPresets;

    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    std::unique_ptr<juce::PropertiesFile> interfaceSettings;

    juce::Component workspace;

    std::unique_ptr<ArsNovaUI::ScaledView> scaledView;
    std::unique_ptr<juce::FileChooser>     fileChooser;

    ArsNovaUI::PopupWindowLauncher settingsLauncher { "Settings" };

    CorpusBar      corpusBar;
    ParameterPanel parameterPanel;
    CorpusMap      corpusMap;
    KeyboardBar    keyboardBar;
    MappingSession mappingSession;

    int panelWidth = ParameterPanel::defaultWidth;

    static constexpr int minimumMapWidth  = 240;
    static constexpr int minimumMapHeight = 200;

    static constexpr int openingWidth  = 960;
    static constexpr int openingHeight = 560;

    static constexpr int maximumWindowSide = 8192;
    static constexpr int timerHz           = 60;
};
