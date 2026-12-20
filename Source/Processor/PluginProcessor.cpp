module;

#include <juce_events/juce_events.h>

module KitCat.Processor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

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
    settings.addListener(&patchFiles.unsavedChanges);
    colourPresets.addListener(&patchFiles.unsavedChanges);

    corpusLoader.onPublished = [this](bool restored) {
        if (! restored) {
            patchFiles.unsavedChanges.setHasChanges(true);
        }

        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    };
}

KitCatAudioProcessor::~KitCatAudioProcessor()
{
    corpusLoader.onPublished = nullptr;

    colourPresets.removeListener(&patchFiles.unsavedChanges);
    settings.removeListener(&patchFiles.unsavedChanges);
    settings.removeListener(this);
}

void KitCatAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const TargetAnalyser::Settings analyserSettings { SliceAnalysis::sampleRate, LiveInput::windowSize, LiveInput::hopSize, SliceAnalysis().bandCount, TargetAnalyser::maximumCoefficients };

    juce::ignoreUnused(samplesPerBlock);

    hostSampleRate = SliceAnalysis::sampleRate;

    if (sampleRate > 0.0) {
        hostSampleRate = sampleRate;
    }

    slicePlayer.prepare(hostSampleRate);
    liveInput.prepare(hostSampleRate);
    targetAnalyser.prepare(analyserSettings);

    targetMatcher.reset();

    liveMatchingWasOn = false;
}

void KitCatAudioProcessor::releaseResources()
{
}

void KitCatAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    juce::ScopedNoDenormals noDenormals;

    CorpusPublisher::BlockScope scope { corpusPublisher };

    const int inputChannels = std::min(getTotalNumInputChannels(), buffer.getNumChannels());

    const BlockSettings block = readBlockSettings(inputChannels);

    switchLiveMatching(block.liveMatching);

    slicePlayer.beginBlock(buffer, scope.corpus, block.fadeSeconds, block.lengthSeconds);

    runSamples(buffer, midiMessages, block, scope.corpus);

    slicePlayer.endBlock();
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
    state.addChild(patchFiles.patch.createCopy(), -1, nullptr);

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
    return false;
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

juce::AudioProcessorEditor* KitCatAudioProcessor::createEditor()
{
    return nullptr;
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
    const double length = lengthMilliseconds->load(std::memory_order_relaxed) / millisecondsPerSecond;
    const double fade   = fadeMilliseconds->load(std::memory_order_relaxed) / millisecondsPerSecond;

    if (length > 0.0) {
        return length + fade;
    }

    return corpusLoader.longestSliceSeconds.load() + fade;
}

int KitCatAudioProcessor::getNumPrograms()
{
    return 1;
}

int KitCatAudioProcessor::getCurrentProgram()
{
    return 0;
}

juce::String KitCatAudioProcessor::loadPatchData(const juce::MemoryBlock& data)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (data.isEmpty() || data.getSize() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return "The patch size is invalid.";
    }

    const int size = static_cast<int>(data.getSize());

    const std::unique_ptr<juce::XmlElement> xml = getXmlFromBinary(data.getData(), size);

    juce::ValueTree restored;

    if (xml != nullptr) {
        restored = juce::ValueTree::fromXml(*xml);
    }

    if (! restored.hasType(StateIdentifiers::KitCatState)) {
        return "This file is not a Kit-Cat patch.";
    }

    if (static_cast<int>(restored.getProperty(StateIdentifiers::StateVersion, 0)) > StateIdentifiers::stateVersion) {
        return "The patch was made by a newer version of Kit-Cat.";
    }

    setStateInformation(data.getData(), size);

    return {};
}

bool KitCatAudioProcessor::savePatchFile()
{
    const juce::File patchFile(patchFiles.patch[StateIdentifiers::PatchFile].toString());

    juce::MemoryBlock patchState;

    getStateInformation(patchState);

    if (! patchFile.hasFileExtension(PatchFiles::patchExtension) || patchFile.isSymbolicLink()
        || patchFile.getParentDirectory().createDirectory().failed()) {
        return false;
    }

    const bool written = patchFile.replaceWithData(patchState.getData(), patchState.getSize());

    if (written) {
        patchFiles.unsavedChanges.setHasChanges(false);
        patchFiles.recentPatches.record(patchFile);
    }

    return written;
}

void KitCatAudioProcessor::clearState()
{
    JUCE_ASSERT_MESSAGE_THREAD

    for (juce::AudioProcessorParameter* parameter : getParameters()) {
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }

    settings.setProperty(StateIdentifiers::MidiMappings, juce::String(), nullptr);
    settings.setProperty(StateIdentifiers::MidiLearn, true, nullptr);

    corpusLoader.clear();

    syncParameterTree();

    undoManager.clearUndoHistory();
}

void KitCatAudioProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    const bool projectProperty = property == StateIdentifiers::MidiMappings || property == StateIdentifiers::MidiLearn || property == StateIdentifiers::CorpusPath;

    if (tree == settings && projectProperty) {
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }
}

void KitCatAudioProcessor::restoreParameters(const juce::ValueTree& restored)
{
    for (const Parameters::Spec& spec : Parameters::specs) {
        juce::RangedAudioParameter* parameter = parameters.getParameter(spec.id.toString());

        const juce::ValueTree parameterState = restored.getChildWithProperty(Parameters::idProperty, spec.id.toString());

        juce::var saved = restored[spec.id];

        if (parameterState.isValid()) {
            saved = parameterState[Parameters::valueProperty];
        }

        const float value = std::clamp(readSavedNumber(saved, spec.defaultValue), spec.lowest, spec.highest);

        if (parameter != nullptr) {
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        }
    }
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

    patchFiles.restore(restored.getChildWithName(StateIdentifiers::Patch));

    syncParameterTree();

    patchFiles.unsavedChanges.setHasChanges(false);
}

void KitCatAudioProcessor::syncParameterTree()
{
    for (const Parameters::Spec& spec : Parameters::specs) {
        const juce::RangedAudioParameter* parameter = parameters.getParameter(spec.id.toString());

        juce::ValueTree parameterState = settings.getChildWithProperty(Parameters::idProperty, spec.id.toString());

        if (parameter != nullptr && parameterState.isValid()) {
            parameterState.setProperty(Parameters::valueProperty, parameter->convertFrom0to1(parameter->getValue()), nullptr);
        }
    }
}

void KitCatAudioProcessor::switchLiveMatching(bool liveMatching) noexcept
{
    const AudioUIBridge::LivePuck hiddenPuck { CorpusAnalysis::mapCentre, 0.0f, false };

    if (liveMatching && ! liveMatchingWasOn) {
        liveInput.reset();
    }

    if (! liveMatching && livePuckShown) {
        (void) audioUIBridge.pucks.push(hiddenPuck);

        livePuckShown = false;
    }

    liveMatchingWasOn = liveMatching;
}

void KitCatAudioProcessor::runSamples(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages, const BlockSettings& block, const CorpusAnalysis::Result* corpus) noexcept
{
    const int numSamples = buffer.getNumSamples();

    const float channelShare = 1.0f / static_cast<float>(std::max(1, block.inputChannels));

    juce::MidiBufferIterator event = midiMessages.cbegin();

    for (int sample = 0; block.liveMatching && sample < numSamples; ++sample) {
        float monoSample = 0.0f;

        for (; event != midiMessages.cend() && (*event).samplePosition <= sample; ++event) {
            handleMidiEvent(*event, corpus);
        }

        for (int channel = 0; channel < block.inputChannels; ++channel) {
            monoSample += buffer.getReadPointer(channel)[sample];
        }

        if (liveInput.push(monoSample * channelShare)) {
            analyseLiveHop(sample, block, corpus);
        }
    }

    for (; event != midiMessages.cend(); ++event) {
        handleMidiEvent(*event, corpus);
    }
}

void KitCatAudioProcessor::handleMidiEvent(const juce::MidiMessageMetadata& metadata, const CorpusAnalysis::Result* corpus) noexcept
{
    if (metadata.numBytes < noteMessageSize) {
        return;
    }

    const unsigned char status   = metadata.data[0] & statusTypeMask;
    const unsigned char note     = metadata.data[1];
    const unsigned char velocity = metadata.data[2];

    const bool isNoteOn  = status == noteOnStatus && velocity > 0;
    const bool isNoteOff = status == noteOffStatus || (status == noteOnStatus && velocity == 0);

    const int sliceIndex = noteMappings.sliceFor(note);

    AudioUIBridge::MidiNoteEvent noteEvent { note, 0.0f, AudioUIBridge::NoteKind::NoteOff };

    if (note > largestDataByte || velocity > largestDataByte || ! (isNoteOn || isNoteOff)) {
        return;
    }

    if (isNoteOn) {
        noteEvent.velocity = static_cast<float>(velocity) * velocityScale;
        noteEvent.kind     = AudioUIBridge::NoteKind::NoteOn;
    }

    if (isNoteOn && corpus != nullptr && sliceIndex >= 0 && sliceIndex < static_cast<int>(corpus->slices.size())) {
        slicePlayer.start(SlicePlayer::SlotKind::Slice, sliceIndex, noteEvent.velocity, metadata.samplePosition);

        (void) audioUIBridge.flashes.push({ sliceIndex });
    }

    (void) audioUIBridge.midiNotes.push(noteEvent);
}

void KitCatAudioProcessor::analyseLiveHop(int sample, const BlockSettings& block, const CorpusAnalysis::Result* corpus) noexcept
{
    const TargetAnalyser::TargetFeatures features = targetAnalyser.processFrame(liveInput.window(), LiveInput::windowSize);

    if (features.rms < block.gateGain || corpus == nullptr) {
        (void) audioUIBridge.pucks.push({ CorpusAnalysis::mapCentre, features.rms, false });

        livePuckShown = false;

        return;
    }

    const TargetMatcher::MatchResult match = targetMatcher.match(features, *corpus, block.matching);

    if (match.sliceIndex >= 0) {
        const float grainGain = std::clamp(features.rms * grainGainScale, minimumGrainGain, 1.0f);

        slicePlayer.start(SlicePlayer::SlotKind::Grain, match.sliceIndex, grainGain, sample);

        (void) audioUIBridge.flashes.push({ match.sliceIndex });
        (void) audioUIBridge.pucks.push({ match.mapPosition, features.rms, true });

        livePuckShown = true;
    }
}

KitCatAudioProcessor::BlockSettings KitCatAudioProcessor::readBlockSettings(int inputChannels) const noexcept
{
    const float liveMatchingValue = liveMatchingEnabled->load(std::memory_order_relaxed);
    const float gateDecibels      = inputGateThresholdDb->load(std::memory_order_relaxed);
    const float candidateValue    = candidateCount->load(std::memory_order_relaxed);

    BlockSettings block;

    block.matching.pitchWeight       = pitchWeight->load(std::memory_order_relaxed);
    block.matching.repetitionPenalty = repetitionPenalty->load(std::memory_order_relaxed);
    block.matching.candidateCount    = juce::roundToInt(candidateValue);

    block.gateGain      = juce::Decibels::decibelsToGain(gateDecibels);
    block.fadeSeconds   = fadeMilliseconds->load(std::memory_order_relaxed) / millisecondsPerSecond;
    block.lengthSeconds = lengthMilliseconds->load(std::memory_order_relaxed) / millisecondsPerSecond;
    block.inputChannels = inputChannels;
    block.liveMatching  = liveMatchingValue > Parameters::onThreshold && inputChannels > 0;

    return block;
}

float KitCatAudioProcessor::readSavedNumber(const juce::var& saved, float fallback)
{
    double number = 0.0;

    if (saved.isString()) {
        const juce::String text = saved.toString().trim();

        if (text.equalsIgnoreCase("true")) {
            return 1.0f;
        }

        if (text.equalsIgnoreCase("false")) {
            return 0.0f;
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

    if (! std::isfinite(number)) {
        return fallback;
    }

    return static_cast<float>(number);
}
