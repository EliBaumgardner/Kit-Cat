module;

#include <juce_events/juce_events.h>

module KitCat.Processor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

CorpusLoader::CorpusLoader(juce::ValueTree settings, juce::AudioProcessorValueTreeState& parameters, CorpusPublisher& corpusPublisher, SlicePlayer& slicePlayer)
    : settings       (settings),
      parameters     (parameters),
      corpusPublisher(corpusPublisher),
      slicePlayer    (slicePlayer)
{
}

CorpusLoader::~CorpusLoader()
{
    stopTimer();

    analysisPool.removeAllJobs(true, 0);
}

void CorpusLoader::analyse(const juce::File& fileOrFolder)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (fileOrFolder == juce::File()) {
        return;
    }

    startJob("Analysing " + fileOrFolder.getFileName() + "...", [fileOrFolder](const CorpusAnalysis& analysis) { return JobOutcome { analysis.analyse(fileOrFolder), {} }; });
}

void CorpusLoader::restore(const juce::String& savedJson)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const juce::File fallback = juce::File::createFileWithoutCheckingPath(settings[StateIdentifiers::CorpusPath].toString());

    if (savedJson.isEmpty() && fallback == juce::File()) {
        clear();
        return;
    }

    if (savedJson.isEmpty()) {
        startJob("Analysing " + fallback.getFileName() + "...", [fallback](const CorpusAnalysis& analysis) { return JobOutcome { analysis.analyse(fallback), {}, true }; });
        return;
    }

    startJob("Reopening the saved analysis...", [savedJson, fallback](const CorpusAnalysis& analysis) {
        juce::var json;

        JobOutcome outcome;

        outcome.result.error = "The saved analysis is damaged";
        outcome.restored     = true;

        if (juce::JSON::parse(savedJson, json).wasOk()) {
            outcome.result = analysis.fromJson(json, fallback.getParentDirectory());
        }

        if (outcome.result.error.isEmpty() || outcome.result.error == SliceAnalysis::stoppedError || fallback == juce::File()) {
            return outcome;
        }

        const juce::String reason = outcome.result.error;

        outcome.result = analysis.analyse(fallback);
        outcome.notice = "The saved analysis could not be reopened (" + reason + "), so it was made again; mapped notes may play other slices.";

        return outcome;
    });
}

void CorpusLoader::clear()
{
    JUCE_ASSERT_MESSAGE_THREAD

    latestRequest += 1;

    analysisPool.removeAllJobs(true, 0);

    (void) slicePlayer.commands.push({ SlicePlayer::CommandKind::FadeOutAll, -1 });

    {
        const juce::ScopedLock lock(analysisJsonLock);

        analysisJson.clear();
    }

    longestSliceSeconds.store(0.0);

    settings.setProperty(StateIdentifiers::CorpusPath, juce::String(), nullptr);

    corpusPublisher.withdraw();

    if (corpusPublisher.collectRetired()) {
        startTimer(collectionIntervalMilliseconds);
    }

    statusText = emptyStatus;
    state      = AnalysisState::Idle;

    sendChangeMessage();
}

CorpusAnalysis CorpusLoader::readSettings() const
{
    const auto value = [this](const juce::Identifier& id) { return parameters.getRawParameterValue(id.toString())->load(); };

    CorpusAnalysis analysis;

    analysis.slicing.slicingMode           = static_cast<SliceAnalysis::SlicingMode>(juce::roundToInt(value(StateIdentifiers::SlicingMode)));
    analysis.slicing.threshold             = value(StateIdentifiers::OnsetThreshold);
    analysis.slicing.onsetMetric           = static_cast<SliceAnalysis::OnsetMetric>(juce::roundToInt(value(StateIdentifiers::OnsetMetric)));
    analysis.slicing.minimumSliceFrames    = juce::roundToInt(value(StateIdentifiers::MinimumSliceFrames));
    analysis.slicing.grainSizeMilliseconds = value(StateIdentifiers::GrainSizeMilliseconds);
    analysis.slicing.grainHopMilliseconds  = value(StateIdentifiers::GrainHopMilliseconds);
    analysis.slicing.coefficientCount      = juce::roundToInt(value(StateIdentifiers::CoefficientCount));
    analysis.layout.neighbourCount         = juce::roundToInt(value(StateIdentifiers::NeighbourCount));
    analysis.layout.minimumDistance        = value(StateIdentifiers::MinimumDistance);
    analysis.layout.seed                   = mapSeed;

    return analysis;
}

juce::String CorpusLoader::savedAnalysis() const
{
    const juce::ScopedLock lock(analysisJsonLock);

    return analysisJson;
}

void CorpusLoader::startJob(const juce::String& status, Job job)
{
    juce::WeakReference<CorpusLoader> loader(this);

    CorpusAnalysis analysis = readSettings();

    latestRequest += 1;
    statusText = status;
    state      = AnalysisState::Analysing;

    analysis.shouldStop = [] { return juce::ThreadPoolJob::getCurrentThreadPoolJob()->shouldExit(); };

    (void) slicePlayer.commands.push({ SlicePlayer::CommandKind::FadeOutAll, -1 });

    sendChangeMessage();

    analysisPool.removeAllJobs(true, 0);

    analysisPool.addJob([loader, job = std::move(job), analysis = std::move(analysis), request = latestRequest] {
        std::shared_ptr<JobOutcome> outcome = std::make_shared<JobOutcome>(runJob(job, analysis));

        juce::MessageManager::callAsync([loader, outcome, request] {
            if (loader != nullptr && request == loader->latestRequest) {
                loader->finishJob(outcome);
            }
        });
    });
}

void CorpusLoader::finishJob(std::shared_ptr<JobOutcome> outcome)
{
    std::shared_ptr<CorpusAnalysis::Result> corpus(outcome, &outcome->result);

    statusText = describe(*outcome);
    state      = AnalysisState::Idle;

    if (corpus->error.isEmpty()) {
        publishCorpus(corpus, outcome->restored);
    }

    sendChangeMessage();
}

void CorpusLoader::publishCorpus(std::shared_ptr<CorpusAnalysis::Result> corpus, bool restored)
{
    const juce::var json = CorpusAnalysis::toJson(*corpus, corpus->source.getParentDirectory());

    const juce::String jsonText = juce::JSON::toString(json, true, std::numeric_limits<double>::max_digits10);

    double longest = 0.0;

    for (const CorpusAnalysis::Slice& slice : corpus->slices) {
        const double sliceSeconds = static_cast<double>(slice.sound.endSample - slice.sound.startSample) / corpus->sampleRate;

        longest = std::max(longest, sliceSeconds);
    }

    {
        const juce::ScopedLock lock(analysisJsonLock);

        analysisJson = jsonText;
    }

    longestSliceSeconds.store(longest);

    settings.setProperty(StateIdentifiers::CorpusPath, corpus->source.getFullPathName(), nullptr);

    corpusPublisher.publish(corpus);

    if (corpusPublisher.collectRetired()) {
        startTimer(collectionIntervalMilliseconds);
    }

    if (onPublished != nullptr) {
        onPublished(restored);
    }
}

void CorpusLoader::timerCallback()
{
    if (! corpusPublisher.collectRetired()) {
        stopTimer();
    }
}

CorpusLoader::JobOutcome CorpusLoader::runJob(const Job& job, const CorpusAnalysis& analysis)
{
    JobOutcome outcome;

    try {
        outcome = job(analysis);
    } catch (const std::exception& exception) {
        outcome.result       = {};
        outcome.result.error = "The analysis failed: " + juce::String(exception.what());
    } catch (...) {
        outcome.result       = {};
        outcome.result.error = "The analysis failed";
    }

    return outcome;
}

juce::String CorpusLoader::describe(const JobOutcome& outcome)
{
    const CorpusAnalysis::Result& result = outcome.result;

    const int sliceCount = static_cast<int>(result.slices.size());

    juce::String text;
    juce::String fileWord = " files";

    if (result.error.isNotEmpty()) {
        return result.error;
    }

    if (result.files.size() == 1) {
        fileWord = " file";
    }

    text << sliceCount << " slices from " << result.files.size() << fileWord;

    if (! result.skippedFiles.isEmpty()) {
        juce::StringArray names;

        for (const juce::File& file : result.skippedFiles) {
            names.add(file.getFileName());
        }

        text << "; left out " << result.skippedFiles.size() << " that could not be read: " << names.joinIntoString(", ");
    }

    if (outcome.notice.isNotEmpty()) {
        text << ". " << outcome.notice;
    }

    return text;
}
