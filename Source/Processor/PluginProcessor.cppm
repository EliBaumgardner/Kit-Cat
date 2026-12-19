module;

#include <juce_core/juce_core.h>

export module KitCat.Processor:PluginProcessor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

import :AudioUIBridge;
import :CommandFifo;
import :CorpusLoader;
import :CorpusPublisher;
import :LiveInput;
import :NoteMappings;
import :SlicePlayer;
import :StateIdentifiers;
import :TargetAnalyser;
import :TargetMatcher;

/*
    The plugin instance without its editor, owner of everything the sound depends on: the settings,
    the corpus and its analysis, the table of MIDI note mappings, the live engine and the bridge to
    the screen. It outlives any editor window. The host creates KitCatPlugin, which derives from it
    and adds the editor, so the processor builds and links without any editor code; on its own it
    has no editor (hasEditor is false and createEditor returns nullptr).

    parameters is the AudioProcessorValueTreeState of every numeric, choice and on-off setting
    (Parameters), each a host parameter with its range, so a host can show it and automate the
    live matching and playback ones. Its state, settings, is one ValueTree of type KitCatState: a
    PARAM child per parameter, plus the CorpusPath, MidiMappings and MidiLearn properties. The
    audio thread reads parameter values through the atomics getRawParameterValue gives;
    noteMappings listens to MidiMappings. undoManager holds the edits made in the editor; the host
    parameters themselves are not undone through it.

    getStateInformation saves settings with colourPresets, StateVersion and the published
    corpus's analysis (AnalysisData). setStateInformation reads a saved state of this version or
    the first one, in which each setting was a property of the tree: it sets every parameter from
    the saved value (the value of the parameter's PARAM child, or in the first version the tree's
    property), brought into its range, or from its default when the state has none or it is not
    a number, ignores properties it does not know, copies CorpusPath, MidiMappings and
    MidiLearn (each back to its default when absent), keeps the current colour presets when the
    state has none, clears the undo history and calls CorpusLoader::restore. The parameters are
    set at once from any thread; the rest (restoreProperties) runs on the message thread, which the
    tree, its listeners and the analysis job belong to, posted there when the host restores from
    another. A change to the mappings, the MIDI learn switch or the corpus tells the
    host the project has changed (updateHostDisplay).

    processBlock reads the parameters once into BlockSettings (readBlockSettings) and goes through
    the block in time order (runSamples): each input sample is read before the player renders over
    it, and each event and hop starts its sound at its own sample. At each MIDI event's sample, a
    note-on whose note noteMappings maps starts that slice at the note's velocity and sends a
    flash; every note-on and note-off also goes to AudioUIBridge as a note event, and a note-off
    stops nothing; handleMidiEvent reads the raw bytes, since building a juce::MidiMessage
    allocates for messages over 8 bytes. With live matching on, each input sample, mixed to mono,
    goes into LiveInput, and at each completed hop TargetAnalyser reads the last window; above the
    input gate TargetMatcher picks a slice, which starts as a grain at that sample, with a gain
    following the input's level and scaled down by how many grains overlap, and AudioUIBridge gets
    a flash and a puck. Turning live matching on empties LiveInput, so no input from before reaches
    a window; turning it off sends one inactive puck (switchLiveMatching). SlicePlayer replaces the
    input with the slices and grains. The block holds CorpusPublisher::BlockScope for its whole
    length and is declared nonblocking: it never allocates, locks or waits. getTailLengthSeconds is
    the longest the published corpus can sound after the input stops.
*/

export class KitCatAudioProcessor : public juce::AudioProcessor, private juce::ValueTree::Listener
{
public:
    KitCatAudioProcessor();
    ~KitCatAudioProcessor() override;

    void prepareToPlay       (double sampleRate, int samplesPerBlock) override;
    void releaseResources    () override;
    void processBlock        (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]] override;
    void setCurrentProgram   (int index) override;
    void changeProgramName   (int index, const juce::String& newName) override;
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    bool hasEditor              () const override;
    bool acceptsMidi            () const override;
    bool producesMidi           () const override;
    bool isMidiEffect           () const override;

    juce::AudioProcessorEditor* createEditor () override;

    const juce::String getName        () const override;
    const juce::String getProgramName (int index) override;

    double getTailLengthSeconds () const override;

    int getNumPrograms    () override;
    int getCurrentProgram () override;

    juce::UndoManager undoManager;

    juce::AudioProcessorValueTreeState parameters;

    juce::ValueTree settings;
    juce::ValueTree colourPresets { ArsNovaUI::InterfaceIdentifiers::ColourPresets };

    CorpusPublisher corpusPublisher;

    SlicePlayer slicePlayer;

    CorpusLoader corpusLoader;

    AudioUIBridge audioUIBridge;

    NoteMappings noteMappings;

private:
    struct BlockSettings;

    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    void restoreParameters (const juce::ValueTree& restored);
    void restoreProperties (const juce::ValueTree& restored);

    void switchLiveMatching (bool liveMatching) noexcept;
    void runSamples         (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages, const BlockSettings& block, const CorpusAnalysis::Result* corpus) noexcept;
    void handleMidiEvent    (const juce::MidiMessageMetadata& metadata, const CorpusAnalysis::Result* corpus) noexcept;
    void analyseLiveHop     (int sample, const BlockSettings& block, const CorpusAnalysis::Result* corpus) noexcept;

    [[nodiscard]] BlockSettings readBlockSettings (int inputChannels) const noexcept;

    [[nodiscard]] static float readSavedNumber (const juce::var& saved, float fallback);

    struct BlockSettings
    {
        TargetMatcher::Settings matching;

        float gateGain = 0.0f;

        double fadeSeconds   = 0.0;
        double lengthSeconds = 0.0;

        int inputChannels = 0;

        bool liveMatching = false;
    };

    LiveInput liveInput;

    TargetAnalyser targetAnalyser;

    TargetMatcher targetMatcher;

    std::atomic<float>* liveMatchingEnabled  = nullptr;
    std::atomic<float>* inputGateThresholdDb = nullptr;
    std::atomic<float>* pitchWeight          = nullptr;
    std::atomic<float>* candidateCount       = nullptr;
    std::atomic<float>* repetitionPenalty    = nullptr;
    std::atomic<float>* fadeMilliseconds     = nullptr;
    std::atomic<float>* lengthMilliseconds   = nullptr;

    double hostSampleRate = SliceAnalysis::sampleRate;

    bool liveMatchingWasOn = false;
    bool livePuckShown     = false;

    static constexpr float grainGainScale   = 2.0f;
    static constexpr float minimumGrainGain = 0.1f;

    static constexpr unsigned char noteOffStatus  = 0x80;
    static constexpr unsigned char noteOnStatus   = 0x90;
    static constexpr unsigned char statusTypeMask = 0xf0;
    static constexpr unsigned char largestDataByte = 127;

    static constexpr int noteMessageSize = 3;

    static constexpr float  velocityScale         = 1.0f / largestDataByte;
    static constexpr double millisecondsPerSecond = 1000.0;

    JUCE_DECLARE_WEAK_REFERENCEABLE(KitCatAudioProcessor)
};
