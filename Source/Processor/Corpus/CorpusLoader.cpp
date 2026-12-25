module KitCat.Processor;

import "JuceKit/JuceProcessor.h";

CorpusLoader::CorpusLoader(juce::ValueTree settings, juce::AudioProcessorValueTreeState& parameters, JuceKit::SnapshotPublisher<CorpusAnalysis::Result>& corpusPublisher, SlicePlayer& slicePlayer)
    : settings       (settings),
      parameters     (parameters),
      corpusPublisher(corpusPublisher),
      slicePlayer    (slicePlayer),
      analysisQueue  (
          [](const JobRequest& request, const std::function<bool()>& isAbandoned) {
              CorpusAnalysis analysis = request.analysis;

              analysis.shouldStop = isAbandoned;

              return request.job(analysis);
          },
          failedOutcome)
{
    latestJob.onFinished = [this](const std::shared_ptr<JuceKit::JobQueue<JobRequest, JobOutcome>::Ticket>& finished) {
        const std::shared_ptr<CorpusAnalysis::Result> corpus(finished, &finished->output.result);

        finishJob(corpus, finished->output);
    };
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

    latestJob.cancel();

    (void) slicePlayer.commands.push({ SlicePlayer::CommandKind::FadeOutAll, -1 });

    savedAnalysis.clear();

    longestSliceSeconds.store(0.0);

    settings.setProperty(StateIdentifiers::CorpusPath, juce::String(), nullptr);

    corpusPublisher.withdraw();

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

void CorpusLoader::startJob(const juce::String& status, Job job)
{
    statusText = status;
    state      = AnalysisState::Analysing;

    (void) slicePlayer.commands.push({ SlicePlayer::CommandKind::FadeOutAll, -1 });

    sendChangeMessage();

    latestJob.run({ std::move(job), readSettings() });
}

void CorpusLoader::finishJob(std::shared_ptr<CorpusAnalysis::Result> corpus, const JobOutcome& outcome)
{
    statusText = describe(outcome);
    state      = AnalysisState::Idle;

    if (corpus->error.isEmpty()) {
        publishCorpus(std::move(corpus), outcome.restored);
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

    jassert(CorpusAnalysis::validate(*corpus).isEmpty());

    savedAnalysis = jsonText;

    longestSliceSeconds.store(longest);

    settings.setProperty(StateIdentifiers::CorpusPath, corpus->source.getFullPathName(), nullptr);

    corpusPublisher.publish(std::move(corpus));

    if (onPublished != nullptr) {
        onPublished(restored);
    }
}

CorpusLoader::JobOutcome CorpusLoader::failedOutcome(const juce::String& reason)
{
    JobOutcome outcome;

    outcome.result.error = "The analysis failed: " + reason;

    return outcome;
}

juce::String CorpusLoader::describe(const JobOutcome& outcome)
{
    const CorpusAnalysis::Result& result = outcome.result;

    juce::StringArray sentences;

    if (result.error.isNotEmpty()) {
        return result.error;
    }

    if (! result.skippedFiles.isEmpty()) {
        juce::StringArray names;

        for (const juce::File& file : result.skippedFiles) {
            names.add(file.getFileName());
        }

        sentences.add("Left out " + juce::String(result.skippedFiles.size()) + " that could not be read: " + names.joinIntoString(", ") + ".");
    }

    if (outcome.notice.isNotEmpty()) {
        sentences.add(outcome.notice);
    }

    return sentences.joinIntoString(" ");
}
