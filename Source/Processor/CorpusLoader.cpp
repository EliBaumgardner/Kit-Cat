#include "Processor/CorpusLoader.h"
#include "State/StateIdentifiers.h"

#include <limits>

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

void CorpusLoader::analyse()
{
    analyse(juce::File::createFileWithoutCheckingPath(settings[StateIdentifiers::CorpusPath].toString()));
}

void CorpusLoader::analyse(const juce::File& fileOrFolder)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (fileOrFolder == juce::File()) {
        return;
    }

    startJob("Analysing " + fileOrFolder.getFileName() + "...", [fileOrFolder](const CorpusAnalysis& analysis) { return JobOutcome { analysis.analyse(fileOrFolder), {} }; });
}

void CorpusLoader::loadAnalysis(const juce::File& analysisFile)
{
    JUCE_ASSERT_MESSAGE_THREAD

    startJob("Loading " + analysisFile.getFileName() + "...", [analysisFile](const CorpusAnalysis& analysis) { return JobOutcome { analysis.load(analysisFile), {} }; });
}

void CorpusLoader::restore(const juce::String& savedJson)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const juce::File fallback = juce::File::createFileWithoutCheckingPath(settings[StateIdentifiers::CorpusPath].toString());

    if (savedJson.isEmpty()) {
        analyse(fallback);
        return;
    }

    startJob("Reopening the saved analysis...", [savedJson, fallback](const CorpusAnalysis& analysis) {
        juce::var json;

        JobOutcome outcome;

        outcome.result.error = "The saved analysis is damaged";

        if (juce::JSON::parse(savedJson, json).wasOk()) {
            outcome.result = analysis.fromJson(json, fallback.getParentDirectory());
        }

        if (outcome.result.error.isEmpty() || outcome.result.error == SliceAnalysis::stoppedError || fallback == juce::File()) {
            return outcome;
        }

        // The saved slices are gone with their audio, so the corpus is analysed again, and the
        // status says the slices, and so the mappings, may differ.
        const juce::String reason = outcome.result.error;

        outcome.result = analysis.analyse(fallback);
        outcome.notice = "The saved analysis could not be reopened (" + reason + "), so it was made again; mapped notes may play other slices.";

        return outcome;
    });
}

void CorpusLoader::saveAnalysis(const juce::File& analysisFile)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const std::shared_ptr<const CorpusAnalysis::Result> corpus = corpusPublisher.published();

    juce::String error = "There is no analysis to save yet.";

    if (corpus != nullptr) {
        error = CorpusAnalysis::save(*corpus, analysisFile);
    }

    statusText = error.isEmpty() ? "Saved the analysis to " + analysisFile.getFileName() : error;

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

    (void) slicePlayer.push({ SlicePlayer::CommandKind::FadeOutAll, -1 });

    sendChangeMessage();

    analysisPool.removeAllJobs(true, 0);

    analysisPool.addJob([loader, job = std::move(job), analysis = std::move(analysis), request = latestRequest] {
        auto outcome = std::make_shared<JobOutcome>();

        // An exception must not escape into JUCE's pool, which would swallow it and leave the
        // status at "Analysing" for good.
        try {
            *outcome = job(analysis);
        } catch (const std::exception& exception) {
            outcome->result       = {};
            outcome->result.error = "The analysis failed: " + juce::String(exception.what());
        } catch (...) {
            outcome->result       = {};
            outcome->result.error = "The analysis failed";
        }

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
        double longest = 0.0;

        const juce::String json = juce::JSON::toString(CorpusAnalysis::toJson(*corpus, corpus->source.getParentDirectory()), true, std::numeric_limits<double>::max_digits10);

        for (const CorpusAnalysis::Slice& slice : corpus->slices) {
            longest = std::max(longest, static_cast<double>(slice.sound.endSample - slice.sound.startSample) / corpus->sampleRate);
        }

        {
            const juce::ScopedLock lock(analysisJsonLock);

            analysisJson = json;
        }

        longestSliceSeconds.store(longest);

        settings.setProperty(StateIdentifiers::CorpusPath, corpus->source.getFullPathName(), nullptr);

        corpusPublisher.publish(corpus);

        if (corpusPublisher.collectRetired()) {
            startTimer(collectionIntervalMilliseconds);
        }

        if (onPublished != nullptr) {
            onPublished();
        }
    }

    sendChangeMessage();
}

void CorpusLoader::timerCallback()
{
    if (! corpusPublisher.collectRetired()) {
        stopTimer();
    }
}

juce::String CorpusLoader::describe(const JobOutcome& outcome)
{
    const CorpusAnalysis::Result& result = outcome.result;

    juce::String text;

    if (result.error.isNotEmpty()) {
        return result.error;
    }

    text << static_cast<int>(result.slices.size()) << " slices from " << result.files.size() << (result.files.size() == 1 ? " file" : " files");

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
