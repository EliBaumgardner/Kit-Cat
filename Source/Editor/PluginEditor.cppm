export module KitCat.Editor:PluginEditor;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import KitCat.Analysis;
import KitCat.Processor;
import std;

import :CorpusBar;
import :CorpusMap;
import :KeyboardBar;
import :MappingSession;
import :ParameterPanel;

/*
    KitCatAudioProcessorEditor displays short sections of recorded sound as dots on a map and lets
    the user assign each sound to a key. The settings panel slides over the map because shrinking
    the map would move the dots while the user adjusts a setting. The editor reads AudioUIBridge
    to highlight the sounds that playback chose.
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
    JuceKit::SnapshotPublisher<CorpusAnalysis::Result>&   corpusPublisher;
    SlicePlayer&       slicePlayer;
    CorpusLoader&      corpusLoader;
    NoteMappings&      noteMappings;
    juce::UndoManager& undoManager;

    juce::ValueTree settings;
    juce::ValueTree colourPresets;

    KitUI::CustomLookAndFeel lookAndFeel;

    std::unique_ptr<juce::PropertiesFile> interfaceSettings;

    juce::Component workspace;

    std::unique_ptr<KitUI::ScaledView> scaledView;
    std::unique_ptr<juce::FileChooser> fileChooser;

    KitUI::PopupWindowLauncher settingsLauncher { "Settings" };

    CorpusBar      corpusBar;
    ParameterPanel parameterPanel;
    CorpusMap      corpusMap;
    KeyboardBar    keyboardBar;
    MappingSession mappingSession;

    static constexpr int minimumMapWidth  = 240;
    static constexpr int minimumMapHeight = 200;

    static constexpr int openingWidth  = 960;
    static constexpr int openingHeight = 560;

    static constexpr int maximumWindowSide = 8192;
    static constexpr int timerHz           = 60;
};
