export module KitCat.Processor:PluginProcessor;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import KitCat.Analysis;
import std;

import :AudioUIBridge;
import :CorpusLoader;
import :LiveInput;
import :NoteMappings;
import :SlicePlayer;
import :StateIdentifiers;
import :TargetAnalyser;
import :TargetMatcher;

/*
    KitCatAudioProcessor turns live audio, MIDI notes and requests from the map into a mix of
    recorded sounds. It uses one collection of slices for an entire audio block. If a new analysis
    finishes mid-block, a slice number chosen by the matcher still refers to the same recording when
    the player reads it.
*/

export class KitCatAudioProcessor : public juce::AudioProcessor, public JuceKit::PatchStore, private juce::ValueTree::Listener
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

    [[nodiscard]] juce::String loadPatchData (const juce::MemoryBlock& data, const juce::File& file) override;

    [[nodiscard]] JuceKit::PatchFiles::WriteResult savePatchFile (JuceKit::PatchFiles::Replacing replacing) override;

    void clearState () override;

    juce::UndoManager undoManager;

    juce::AudioProcessorValueTreeState parameters;

    juce::ValueTree settings;
    juce::ValueTree colourPresets { JuceKit::InterfaceIdentifiers::ColourPresets };

    JuceKit::SnapshotPublisher<CorpusAnalysis::Result> corpusPublisher;

    SlicePlayer slicePlayer;

    CorpusLoader corpusLoader;

    AudioUIBridge audioUIBridge;

    NoteMappings noteMappings;

    JuceKit::PatchFiles patchFiles { JucePlugin_Name, ".kitcat", JuceKit::PatchFiles::SharedFiles::Allowed };

    JuceKit::StateCopy stateCopy;

    std::atomic<bool> hostPlaying { false };

    JuceKit::HostTestPort::Readings hostReadings;

    JuceKit::HostTestPort hostTestPort { *this, hostReadings, hostPlaying };

private:
    struct BlockSettings;

    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    void restoreParameters    (const juce::ValueTree& restored);
    void restoreProperties    (const juce::ValueTree& restored, const juce::String& stateVersion);
    void writeParameterValues (const juce::ValueTree& state) const;

    [[nodiscard]] juce::ValueTree createState         ();
    [[nodiscard]] juce::ValueTree stateForOtherThread ();

    void recordHostBlock    (int numSamples) noexcept;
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

    std::deque<JuceKit::TreeWatcher> treeWatchers;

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
