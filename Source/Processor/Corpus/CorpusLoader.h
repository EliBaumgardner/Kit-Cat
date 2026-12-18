#pragma once

#include "Processor/Corpus/Analysis/CorpusAnalysis.h"
#include "Processor/Corpus/CorpusPublisher.h"
#include "Processor/Playback/SlicePlayer.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <cstdint>
#include <functional>

/*
    The starter of corpus analysis jobs, with the status the interface shows: statusText and
    state (Idle or Analysing). Jobs run on analysisPool, a single worker thread, so one runs at a
    time.

    analyse analyses a file or folder, loadAnalysis reads a saved analysis file, and restore
    reopens the analysis a project was saved with, falling back to analysing its CorpusPath when
    the saved analysis cannot be read (its audio moved or changed). The slices, and so the
    mappings, may then differ, and the status says so. saveAnalysis writes the published corpus to
    a file straight away. Starting a job reads the analysis settings from the host parameters into
    a CorpusAnalysis (readSettings, with a fixed map seed, so the same corpus and settings always
    give the same map), fades out the slices SlicePlayer is playing, and stops the job in progress.
    A job that throws ends with its message as the error (runJob), so no exception escapes into
    JUCE's pool, which would swallow it and leave the state at Analysing. A finished job's Result
    comes back to the message thread, where it is dropped if a newer job has started since;
    otherwise it sets the status (finishJob) and, without an error, is published (publishCorpus)
    through CorpusPublisher, its source is stored as CorpusPath (only then, so a failed analysis
    never changes the project's corpus), and its JSON is kept for savedAnalysis, which the
    processor writes into the saved state. Every status change sends a change message; a publish
    also calls onPublished.

    While CorpusPublisher holds a replaced corpus a block was still reading, a timer asks it to
    free the corpus once the block has ended. longestSliceSeconds is the longest slice of the
    published corpus, for the processor's tail length.

    The editor calls it from the corpus bar and listens for its change messages, and
    KitCatAudioProcessor::setStateInformation calls restore. A job that finishes after it is
    destroyed does nothing. Everything but savedAnalysis and longestSliceSeconds runs on the
    message thread.
*/

class CorpusLoader : public juce::ChangeBroadcaster, private juce::Timer
{
public:
    enum class AnalysisState;

    CorpusLoader(juce::ValueTree settings, juce::AudioProcessorValueTreeState& parameters, CorpusPublisher& corpusPublisher, SlicePlayer& slicePlayer);
    ~CorpusLoader() override;

    void analyse      (const juce::File& fileOrFolder);
    void loadAnalysis (const juce::File& analysisFile);
    void restore      (const juce::String& analysisJson);
    void saveAnalysis (const juce::File& analysisFile);

    [[nodiscard]] CorpusAnalysis readSettings  () const;
    [[nodiscard]] juce::String   savedAnalysis () const;

    enum class AnalysisState
    {
        Idle,
        Analysing
    };

    std::function<void()> onPublished;

    juce::String statusText = "Load a sample or a folder of samples to map its slices.";

    AnalysisState state = AnalysisState::Idle;

    std::atomic<double> longestSliceSeconds { 0.0 };

    static constexpr unsigned int mapSeed = 42;

    static constexpr int collectionIntervalMilliseconds = 100;

private:
    struct JobOutcome;

    using Job = std::function<JobOutcome(const CorpusAnalysis&)>;

    void startJob      (const juce::String& status, Job job);
    void finishJob     (std::shared_ptr<JobOutcome> outcome);
    void publishCorpus (std::shared_ptr<CorpusAnalysis::Result> corpus);
    void timerCallback () override;

    [[nodiscard]] static JobOutcome   runJob   (const Job& job, const CorpusAnalysis& analysis);
    [[nodiscard]] static juce::String describe (const JobOutcome& outcome);

    struct JobOutcome
    {
        CorpusAnalysis::Result result;

        juce::String notice;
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
