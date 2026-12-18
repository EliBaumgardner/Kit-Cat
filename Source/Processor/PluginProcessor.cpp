#include "Processor/PluginProcessor.h"
#include "State/Parameters.h"

#include <cmath>

KitCatAudioProcessor::KitCatAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters    (*this, nullptr, StateIdentifiers::KitCatState, Parameters::createLayout()),
      settings      (parameters.state),
      corpusLoader  (settings, parameters, corpusPublisher, slicePlayer),
      noteMappings  (settings, undoManager)
{
    const auto raw = [this](const juce::Identifier& id) { return parameters.getRawParameterValue(id.toString()); };

    liveMatchingEnabled  = raw(StateIdentifiers::LiveMatchingEnabled);
    inputGateThresholdDb = raw(StateIdentifiers::InputGateThreshold);
    pitchWeight          = raw(StateIdentifiers::PitchWeight);
    candidateCount       = raw(StateIdentifiers::CandidateCount);
    repetitionPenalty    = raw(StateIdentifiers::RepetitionPenalty);
    fadeMilliseconds     = raw(StateIdentifiers::FadeMilliseconds);
    lengthMilliseconds   = raw(StateIdentifiers::LengthMilliseconds);

    settings.setProperty(StateIdentifiers::CorpusPath, juce::String(), nullptr);
    settings.setProperty(StateIdentifiers::MidiMappings, juce::String(), nullptr);
    settings.setProperty(StateIdentifiers::MidiLearn, true, nullptr);

    settings.addListener(this);

    corpusLoader.onPublished = [this] { updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true)); };
}

KitCatAudioProcessor::~KitCatAudioProcessor()
{
    corpusLoader.onPublished = nullptr;

    settings.removeListener(this);
}

void KitCatAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int bandCount = SliceAnalysis().bandCount;

    hostSampleRate = sampleRate > 0.0 ? sampleRate : SliceAnalysis::sampleRate;

    slicePlayer.prepare(hostSampleRate);
    liveInput.prepare(hostSampleRate);
    targetAnalyser.prepare(SliceAnalysis::sampleRate, LiveInput::windowSize, LiveInput::hopSize, bandCount, TargetAnalyser::maximumCoefficients);

    targetMatcher.reset();

    liveMatchingWasOn = false;
}

void KitCatAudioProcessor::releaseResources()
{
}

void KitCatAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    juce::ScopedNoDenormals noDenormals;

    CorpusPublisher::BlockScope block { corpusPublisher };

    const int numSamples    = buffer.getNumSamples();
    const int inputChannels = std::min(getTotalNumInputChannels(), buffer.getNumChannels());

    const bool liveMatching = parameterValue(liveMatchingEnabled) > 0.5f && inputChannels > 0;

    const LiveSettings live = readLiveSettings();

    const float channelShare = 1.0f / static_cast<float>(std::max(1, inputChannels));

    juce::MidiBufferIterator event = midiMessages.cbegin();

    if (liveMatching && ! liveMatchingWasOn) {
        liveInput.reset();
    }

    if (! liveMatching && livePuckShown) {
        (void) audioUIBridge.pucks.push({ CorpusAnalysis::mapCentre, 0.0f, false });

        livePuckShown = false;
    }

    liveMatchingWasOn = liveMatching;

    slicePlayer.beginBlock(buffer, block.corpus, parameterValue(fadeMilliseconds) / 1000.0, parameterValue(lengthMilliseconds) / 1000.0);

    // Each input sample is read before the player renders over it, and each event and hop starts
    // its sound at its own sample, so sounds start in the order they happen within the block.
    for (int sample = 0; liveMatching && sample < numSamples; ++sample) {
        float monoSample = 0.0f;

        for (; event != midiMessages.cend() && (*event).samplePosition <= sample; ++event) {
            handleMidiEvent(*event, block.corpus);
        }

        for (int channel = 0; channel < inputChannels; ++channel) {
            monoSample += buffer.getReadPointer(channel)[sample];
        }

        if (liveInput.push(monoSample * channelShare)) {
            analyseLiveHop(sample, live, block.corpus);
        }
    }

    for (; event != midiMessages.cend(); ++event) {
        handleMidiEvent(*event, block.corpus);
    }

    slicePlayer.endBlock();
}

void KitCatAudioProcessor::handleMidiEvent(const juce::MidiMessageMetadata& metadata, const CorpusAnalysis::Result* corpus) noexcept
{
    // Read from the raw bytes: building a juce::MidiMessage allocates for messages over 8 bytes.
    if (metadata.numBytes < 3) {
        return;
    }

    const unsigned char status   = metadata.data[0] & 0xf0;
    const unsigned char note     = metadata.data[1];
    const unsigned char velocity = metadata.data[2];

    const bool isNoteOn  = status == noteOnStatus && velocity > 0;
    const bool isNoteOff = status == noteOffStatus || (status == noteOnStatus && velocity == 0);

    if (note > 127 || velocity > 127 || ! (isNoteOn || isNoteOff)) {
        return;
    }

    if (isNoteOn) {
        const int sliceIndex = noteMappings.sliceFor(note);

        const float gain = static_cast<float>(velocity) * velocityScale;

        if (corpus != nullptr && sliceIndex >= 0 && sliceIndex < static_cast<int>(corpus->slices.size())) {
            slicePlayer.start(SlicePlayer::SlotKind::Slice, sliceIndex, gain, metadata.samplePosition);

            (void) audioUIBridge.flashes.push({ sliceIndex });
        }
    }

    (void) audioUIBridge.midiNotes.push({ note, isNoteOn ? static_cast<float>(velocity) * velocityScale : 0.0f, isNoteOn });
}

void KitCatAudioProcessor::analyseLiveHop(int sample, const LiveSettings& live, const CorpusAnalysis::Result* corpus) noexcept
{
    const TargetAnalyser::TargetFeatures features = targetAnalyser.processFrame(liveInput.window(), LiveInput::windowSize);

    if (features.rms < live.gateGain || corpus == nullptr) {
        (void) audioUIBridge.pucks.push({ CorpusAnalysis::mapCentre, features.rms, false });

        livePuckShown = false;

        return;
    }

    const TargetMatcher::MatchResult match = targetMatcher.match(features, *corpus, live.pitchWeight, live.candidateCount, live.repetitionPenalty);

    if (match.sliceIndex >= 0) {
        const float grainGain = std::clamp(features.rms * grainGainScale, minimumGrainGain, 1.0f);

        slicePlayer.start(SlicePlayer::SlotKind::Grain, match.sliceIndex, grainGain, sample);

        (void) audioUIBridge.flashes.push({ match.sliceIndex });
        (void) audioUIBridge.pucks.push({ match.mapPosition, features.rms, true });

        livePuckShown = true;
    }
}

KitCatAudioProcessor::LiveSettings KitCatAudioProcessor::readLiveSettings() const noexcept
{
    LiveSettings live;

    live.gateGain          = juce::Decibels::decibelsToGain(parameterValue(inputGateThresholdDb));
    live.pitchWeight       = parameterValue(pitchWeight);
    live.repetitionPenalty = parameterValue(repetitionPenalty);
    live.candidateCount    = juce::roundToInt(parameterValue(candidateCount));

    return live;
}

void KitCatAudioProcessor::setCurrentProgram(int index)
{
}

void KitCatAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
}

void KitCatAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ValueTree state = parameters.copyState();

    const juce::String analysis = corpusLoader.savedAnalysis();

    state.setProperty(StateIdentifiers::StateVersion, StateIdentifiers::stateVersion, nullptr);

    if (analysis.isNotEmpty()) {
        state.setProperty(StateIdentifiers::AnalysisData, analysis, nullptr);
    }

    state.addChild(colourPresets.createCopy(), -1, nullptr);

    const std::unique_ptr<juce::XmlElement> xml = state.createXml();

    copyXmlToBinary(*xml, destData);
}

void KitCatAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const std::unique_ptr<juce::XmlElement> xml = getXmlFromBinary(data, sizeInBytes);

    juce::ValueTree restored;

    if (xml != nullptr) {
        restored = juce::ValueTree::fromXml(*xml);
    }

    if (! restored.hasType(StateIdentifiers::KitCatState)) {
        return;
    }

    restoreParameters(restored);

    // The tree, its listeners and the analysis job belong to the message thread.
    if (juce::MessageManager::existsAndIsCurrentThread()) {
        restoreProperties(restored);
        return;
    }

    juce::MessageManager::callAsync([processor = juce::WeakReference<KitCatAudioProcessor>(this), restored] {
        if (processor != nullptr) {
            processor->restoreProperties(restored);
        }
    });
}

void KitCatAudioProcessor::restoreParameters(const juce::ValueTree& restored)
{
    for (const Parameters::Spec& spec : Parameters::all()) {
        juce::RangedAudioParameter* parameter = parameters.getParameter(spec.id.toString());

        const juce::ValueTree parameterState = Parameters::parameterTree(restored, spec.id);

        // This version keeps a value in the parameter's PARAM child, the first as a property.
        const juce::var saved = parameterState.isValid() ? parameterState[Parameters::valueProperty] : restored[spec.id];

        const float value = readSavedNumber(saved, spec.defaultValue);

        if (parameter != nullptr) {
            parameter->setValueNotifyingHost(parameter->convertTo0to1(std::clamp(value, spec.lowest, spec.highest)));
        }
    }
}

float KitCatAudioProcessor::readSavedNumber(const juce::var& saved, float fallback)
{
    double number = 0.0;

    if (saved.isString()) {
        const juce::String text = saved.toString().trim();

        if (text.equalsIgnoreCase("true") || text.equalsIgnoreCase("false")) {
            return text.equalsIgnoreCase("true") ? 1.0f : 0.0f;
        }

        if (text.isEmpty() || ! text.containsOnly("-+.0123456789eE")) {
            return fallback;
        }

        number = text.getDoubleValue();
    } else if (saved.isBool() || saved.isInt() || saved.isInt64() || saved.isDouble()) {
        number = static_cast<double>(saved);
    } else {
        return fallback;
    }

    return std::isfinite(number) ? static_cast<float>(number) : fallback;
}

void KitCatAudioProcessor::restoreProperties(const juce::ValueTree& restored)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const juce::ValueTree restoredPresets = restored.getChildWithName(ArsNovaUI::InterfaceIdentifiers::ColourPresets);

    settings.setProperty(StateIdentifiers::CorpusPath, restored[StateIdentifiers::CorpusPath].toString(), nullptr);
    settings.setProperty(StateIdentifiers::MidiMappings, restored[StateIdentifiers::MidiMappings].toString(), nullptr);
    settings.setProperty(StateIdentifiers::MidiLearn, static_cast<bool>(restored.getProperty(StateIdentifiers::MidiLearn, true)), nullptr);

    if (restoredPresets.isValid()) {
        colourPresets.copyPropertiesAndChildrenFrom(restoredPresets, nullptr);
    }

    undoManager.clearUndoHistory();

    corpusLoader.restore(restored[StateIdentifiers::AnalysisData].toString());
}

bool KitCatAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const juce::AudioChannelSet output = layouts.getMainOutputChannelSet();
    const juce::AudioChannelSet input  = layouts.getMainInputChannelSet();

    if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo()) {
        return false;
    }

    if (! input.isDisabled() && input != juce::AudioChannelSet::mono() && input != juce::AudioChannelSet::stereo()) {
        return false;
    }

    return true;
}

bool KitCatAudioProcessor::hasEditor() const
{
    return true;
}

bool KitCatAudioProcessor::acceptsMidi() const
{
    return true;
}

bool KitCatAudioProcessor::producesMidi() const
{
    return false;
}

bool KitCatAudioProcessor::isMidiEffect() const
{
    return false;
}

const juce::String KitCatAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

const juce::String KitCatAudioProcessor::getProgramName(int index)
{
    return {};
}

double KitCatAudioProcessor::getTailLengthSeconds() const
{
    const double length  = parameterValue(lengthMilliseconds) / 1000.0;
    const double longest = length > 0.0 ? length : corpusLoader.longestSliceSeconds.load();

    return longest + parameterValue(fadeMilliseconds) / 1000.0;
}

int KitCatAudioProcessor::getNumPrograms()
{
    return 1;
}

int KitCatAudioProcessor::getCurrentProgram()
{
    return 0;
}

void KitCatAudioProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    const bool projectProperty = property == StateIdentifiers::MidiMappings || property == StateIdentifiers::MidiLearn || property == StateIdentifiers::CorpusPath;

    if (tree == settings && projectProperty) {
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KitCatAudioProcessor();
}
