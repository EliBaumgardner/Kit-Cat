module;

#include <juce_core/juce_core.h>

export module KitCat.Processor:CorpusLoader;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

import :CommandFifo;
import :CorpusPublisher;
import :SlicePlayer;

/*
    CorpusLoader runs corpus analysis jobs on a worker thread and publishes each finished corpus for
    playback. statusText and state (Idle or Analysing) are what the editor shows, and each change to
    them sends a change message. A finished job's statusText is empty unless it has something to
    report: an error, the files left out, or a notice. KitCatAudioProcessor owns it, so a restored project is analysed
    with no editor open.

    analyse analyses a file or folder, and restore reopens the analysis a project or patch was saved
    with. When the saved analysis no longer matches its audio, restore analyses CorpusPath again and
    the status warns that mapped notes may play other slices. Each job goes through startJob, which
    fades playback out and stops the job in progress. clear stops any job and withdraws the corpus,
    for a new patch.

    A finished Result returns to the message thread (finishJob), where it is dropped if a newer job
    has started. Otherwise publishCorpus hands it to CorpusPublisher, writes its source to
    CorpusPath, keeps its JSON for savedAnalysis and calls onPublished, telling it whether the
    corpus was only restored. A failed job leaves the last corpus and CorpusPath alone.
*/

export class CorpusLoader : public juce::ChangeBroadcaster, private juce::Timer
{
public:
    enum class AnalysisState;

    CorpusLoader(juce::ValueTree settings, juce::AudioProcessorValueTreeState& parameters, CorpusPublisher& corpusPublisher, SlicePlayer& slicePlayer);
    ~CorpusLoader() override;

    void analyse (const juce::File& fileOrFolder);
    void restore (const juce::String& analysisJson);
    void clear   ();

    [[nodiscard]] CorpusAnalysis readSettings  () const;
    [[nodiscard]] juce::String   savedAnalysis () const;

    enum class AnalysisState
    {
        Idle,
        Analysing
    };

    std::function<void(bool restored)> onPublished;

    static constexpr const char* emptyStatus = "Load a sample or a folder of samples to map its slices.";

    juce::String statusText = emptyStatus;

    AnalysisState state = AnalysisState::Idle;

    std::atomic<double> longestSliceSeconds { 0.0 };

    static constexpr unsigned int mapSeed = 42;

    static constexpr int collectionIntervalMilliseconds = 100;

private:
    struct JobOutcome;

    using Job = std::function<JobOutcome(const CorpusAnalysis&)>;

    void startJob      (const juce::String& status, Job job);
    void finishJob     (std::shared_ptr<JobOutcome> outcome);
    void publishCorpus (std::shared_ptr<CorpusAnalysis::Result> corpus, bool restored);
    void timerCallback () override;

    [[nodiscard]] static JobOutcome   runJob   (const Job& job, const CorpusAnalysis& analysis);
    [[nodiscard]] static juce::String describe (const JobOutcome& outcome);

    struct JobOutcome
    {
        CorpusAnalysis::Result result;

        juce::String notice;

        bool restored = false;
    };

    juce::ValueTree settings;

    juce::AudioProcessorValueTreeState& parameters;

    CorpusPublisher& corpusPublisher;
    SlicePlayer&     slicePlayer;

    juce::String analysisJson;

    juce::CriticalSection analysisJsonLock;

    std::uint64_t latestRequest = 0;

    juce::ThreadPool analysisPool { 1 };

    JUCE_DECLARE_WEAK_REFERENCEABLE(CorpusLoader)
};
