export module KitCat.Processor:CorpusLoader;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import KitCat.Analysis;
import std;

import :SlicePlayer;

/*
    CorpusLoader prepares recordings for playback in the background. finishJob replaces the
    playable collection only after an analysis succeeds, so a failed load leaves the last sounds
    available. When opening a patch, restore tries the saved analysis first. Keys identify short
    sections of sound by number. Cutting the recordings again could put a different sound under
    the same key.
*/

export class CorpusLoader : public juce::ChangeBroadcaster
{
public:
    enum class AnalysisState;

    CorpusLoader(juce::ValueTree settings, juce::AudioProcessorValueTreeState& parameters, JuceKit::SnapshotPublisher<CorpusAnalysis::Result>& corpusPublisher, SlicePlayer& slicePlayer);

    void analyse (const juce::File& fileOrFolder);
    void restore (const juce::String& savedJson);
    void clear   ();

    [[nodiscard]] CorpusAnalysis readSettings () const;

    enum class AnalysisState
    {
        Idle,
        Analysing
    };

    std::function<void(bool restored)> onPublished;

    static constexpr const char* emptyStatus = "Load a sample or a folder of samples to map its slices.";

    juce::String statusText = emptyStatus;
    juce::String savedAnalysis;

    AnalysisState state = AnalysisState::Idle;

    std::atomic<double> longestSliceSeconds { 0.0 };

    static constexpr unsigned int mapSeed = 42;

private:
    struct JobOutcome;

    using Job = std::function<JobOutcome(const CorpusAnalysis&)>;

    void startJob      (const juce::String& status, Job job);
    void finishJob     (std::shared_ptr<CorpusAnalysis::Result> corpus, const JobOutcome& outcome);
    void publishCorpus (std::shared_ptr<CorpusAnalysis::Result> corpus, bool restored);

    [[nodiscard]] static JobOutcome   failedOutcome (const juce::String& reason);
    [[nodiscard]] static juce::String describe      (const JobOutcome& outcome);

    struct JobOutcome
    {
        CorpusAnalysis::Result result;

        juce::String notice;

        bool restored = false;
    };

    struct JobRequest
    {
        Job job;

        CorpusAnalysis analysis;
    };

    juce::ValueTree settings;

    juce::AudioProcessorValueTreeState& parameters;

    JuceKit::SnapshotPublisher<CorpusAnalysis::Result>& corpusPublisher;

    SlicePlayer& slicePlayer;

    JuceKit::JobQueue<JobRequest, JobOutcome>  analysisQueue;
    JuceKit::LatestJob<JobRequest, JobOutcome> latestJob { analysisQueue };
};
