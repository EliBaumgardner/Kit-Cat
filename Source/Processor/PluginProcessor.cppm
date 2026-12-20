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
import :PatchFiles;
import :SlicePlayer;
import :StateIdentifiers;
import :TargetAnalyser;
import :TargetMatcher;

/*
    KitCatAudioProcessor is the Kit-Cat plugin instance without its window. It owns everything the
    sound depends on, so playback, saving and analysis go on while no editor is open. The host
    creates KitCatPlugin, which derives from it and adds the editor.

    The saved state is settings, the state tree of the AudioProcessorValueTreeState parameters. Each
    host parameter is a PARAM child of settings, and CorpusPath, MidiMappings and MidiLearn are
    properties of the tree. setStateInformation sets the parameters at once from any thread, then
    restoreProperties copies the properties on the message thread and calls CorpusLoader::restore to
    reopen the saved corpus.

    A patch is the same saved state in a file that patchFiles names. savePatchFile writes it,
    loadPatchData checks a file's data before restoring it and gives the reason it cannot, and
    clearState empties the state for a new patch. Each of them, and every restore, writes the
    parameters' values into settings at once, so the tree's later catching up is no edit, and clears
    patchFiles.unsavedChanges. A corpus the user asks for marks a change when it is published; one
    only reopened does not.

    Each call to processBlock handles one audio block, the stretch of audio the host passes in one
    call. runSamples walks the block in time order, so each MIDI note-on and each completed hop of
    live input starts its sound at its own sample. A note-on that noteMappings maps starts its slice
    in SlicePlayer. With live matching on, LiveInput, TargetAnalyser and TargetMatcher turn the
    input into grains. The output holds only what SlicePlayer plays, and AudioUIBridge tells the
    editor what was played.

    processBlock is declared nonblocking: it never allocates, locks or waits. It holds a
    CorpusPublisher::BlockScope for the whole block, so the corpus it reads stays alive until the
    block ends.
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

    [[nodiscard]] juce::String loadPatchData (const juce::MemoryBlock& data);
    [[nodiscard]] bool         savePatchFile ();

    void clearState ();

    juce::UndoManager undoManager;

    juce::AudioProcessorValueTreeState parameters;

    juce::ValueTree settings;
    juce::ValueTree colourPresets { ArsNovaUI::InterfaceIdentifiers::ColourPresets };

    CorpusPublisher corpusPublisher;

    SlicePlayer slicePlayer;

    CorpusLoader corpusLoader;

    AudioUIBridge audioUIBridge;

    NoteMappings noteMappings;

    PatchFiles patchFiles;

private:
    struct BlockSettings;

    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    void restoreParameters (const juce::ValueTree& restored);
    void restoreProperties (const juce::ValueTree& restored);
    void syncParameterTree ();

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
