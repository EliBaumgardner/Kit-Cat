export module KitCat.Editor:PluginEditor;

import "Libraries/JuceInterface.h";
import KitCat.Analysis;
import KitCat.Processor;
import std;

import :CorpusBar;
import :CorpusMap;
import :KeyboardBar;
import :MappingSession;
import :ParameterPanel;

/*
    KitCatAudioProcessorEditor is the plugin's window: CorpusBar along the top, CorpusMap with
    KeyboardBar beneath it, and ParameterPanel lying over the map's right side, so resizing the
    panel slides it across the map and never resizes the map. It exists only while the window is
    open and reaches the processor through references taken in its constructor.

    The editor connects the views to the processor. The corpus bar's file buttons call CorpusLoader,
    its PatchControls save and open patches through the processor, and a slice picked on the map goes to SlicePlayer as a Play command. Gestures on the map and the
    keyboard bar go to MappingSession, and apply shows each Result. showMappings, set as
    NoteMappings::onChanged, redraws the mapped keys after every edit, undo or restored state.

    As a change listener on CorpusLoader, the editor hands CorpusMap each published corpus and
    freezes the map while an analysis runs. Its 60 Hz timer drains AudioUIBridge into the map and
    the keyboard. Interface zoom and theme colour are saved per computer in interfaceSettings, not
    in the project. The window resizes from its edges, as SequenceTree's does, with no corner grip.
*/


export class KitCatAudioProcessorEditor : public juce::AudioProcessorEditor,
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

    void chooseCorpus ();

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
