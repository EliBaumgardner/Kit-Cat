import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import KitCat.Analysis;
import KitCat.Processor;
import KitCat.TestSupport;
import std;

namespace
{
void restoreXml(KitCatAudioProcessor& processor, const juce::XmlElement& xml)
{
    juce::MemoryBlock state;

    juce::AudioProcessor::copyXmlToBinary(xml, state);

    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
}
}

TEST_CASE("every parameter survives saving the state of one processor and restoring it on another", "[state]")
{
    KitCatAudioProcessor processor;
    KitCatAudioProcessor restored;

    juce::MemoryBlock state;

    setParameter(processor, StateIdentifiers::OnsetThreshold, 1.25f);
    setParameter(processor, StateIdentifiers::CoefficientCount, 20.0f);
    setParameter(processor, StateIdentifiers::SlicingMode, 1.0f);
    setParameter(processor, StateIdentifiers::LiveMatchingEnabled, 1.0f);
    setParameter(processor, StateIdentifiers::InputGateThreshold, -55.0f);
    setParameter(processor, StateIdentifiers::LengthMilliseconds, 750.0f);

    processor.getStateInformation(state);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    for (const Parameters::Spec& spec : Parameters::specs) {
        INFO(spec.name);
        CHECK(std::abs(parameterValue(restored, spec.id) - parameterValue(processor, spec.id)) < 1e-4f);
    }
}

TEST_CASE("a state saved by the first version, with settings as properties, is read into the parameters", "[state]")
{
    KitCatAudioProcessor processor;

    juce::XmlElement xml(StateIdentifiers::KitCatState.toString());

    xml.setAttribute(StateIdentifiers::OnsetThreshold.toString(), 0.8);
    xml.setAttribute(StateIdentifiers::CoefficientCount.toString(), 20);
    xml.setAttribute(StateIdentifiers::LiveMatchingEnabled.toString(), "1");
    xml.setAttribute(StateIdentifiers::FadeMilliseconds.toString(), 25.0);
    xml.setAttribute(StateIdentifiers::MidiMappings.toString(), "60:4");

    restoreXml(processor, xml);

    CHECK(std::abs(parameterValue(processor, StateIdentifiers::OnsetThreshold) - 0.8f) < 1e-4f);
    CHECK(parameterValue(processor, StateIdentifiers::CoefficientCount) == 20.0f);
    CHECK(parameterValue(processor, StateIdentifiers::LiveMatchingEnabled) == 1.0f);
    CHECK(parameterValue(processor, StateIdentifiers::FadeMilliseconds) == 25.0f);
    CHECK(processor.noteMappings.sliceFor(60) == 4);
}

TEST_CASE("unreadable or out-of-range saved values fall back to the default or the nearest allowed value", "[state]")
{
    KitCatAudioProcessor processor;

    juce::XmlElement xml(StateIdentifiers::KitCatState.toString());

    xml.setAttribute(StateIdentifiers::OnsetThreshold.toString(), "abc");
    xml.setAttribute(StateIdentifiers::PitchWeight.toString(), "nan");
    xml.setAttribute(StateIdentifiers::RepetitionPenalty.toString(), "1e999");
    xml.setAttribute(StateIdentifiers::CoefficientCount.toString(), 500);
    xml.setAttribute(StateIdentifiers::FadeMilliseconds.toString(), -20);

    restoreXml(processor, xml);

    CHECK(parameterValue(processor, StateIdentifiers::OnsetThreshold) == Parameters::find(StateIdentifiers::OnsetThreshold).defaultValue);
    CHECK(parameterValue(processor, StateIdentifiers::PitchWeight) == Parameters::find(StateIdentifiers::PitchWeight).defaultValue);
    CHECK(parameterValue(processor, StateIdentifiers::RepetitionPenalty) == Parameters::find(StateIdentifiers::RepetitionPenalty).defaultValue);
    CHECK(parameterValue(processor, StateIdentifiers::CoefficientCount) == static_cast<float>(SliceAnalysis::maximumCoefficientCount));
    CHECK(parameterValue(processor, StateIdentifiers::FadeMilliseconds) == Parameters::find(StateIdentifiers::FadeMilliseconds).lowest);
}

TEST_CASE("a state that is not Kit-Cat's, or not XML at all, changes nothing", "[state]")
{
    KitCatAudioProcessor processor;

    const char garbage[] = "this is not a plugin state";

    juce::XmlElement other("SomethingElse");

    setParameter(processor, StateIdentifiers::OnsetThreshold, 2.0f);

    other.setAttribute(StateIdentifiers::OnsetThreshold.toString(), 5.0);

    processor.setStateInformation(garbage, static_cast<int>(sizeof(garbage)));
    restoreXml(processor, other);

    CHECK(parameterValue(processor, StateIdentifiers::OnsetThreshold) == 2.0f);
}

TEST_CASE("an edit to a setting through the settings tree reaches the parameter and is undone with it", "[state]")
{
    KitCatAudioProcessor processor;

    juce::ValueTree threshold = processor.settings.getChildWithProperty(Parameters::idProperty, StateIdentifiers::OnsetThreshold.toString());

    REQUIRE(threshold.isValid());

    processor.undoManager.beginNewTransaction();

    threshold.setProperty(Parameters::valueProperty, 3.0f, &processor.undoManager);

    CHECK(parameterValue(processor, StateIdentifiers::OnsetThreshold) == 3.0f);

    processor.undoManager.undo();

    CHECK(parameterValue(processor, StateIdentifiers::OnsetThreshold) == Parameters::find(StateIdentifiers::OnsetThreshold).defaultValue);
}

TEST_CASE("MIDI learn is on by default and survives saving and restoring", "[state]")
{
    KitCatAudioProcessor processor;
    KitCatAudioProcessor restored;

    juce::MemoryBlock state;

    CHECK(processor.noteMappings.isLearnEnabled());

    processor.noteMappings.setLearnEnabled(false);
    processor.getStateInformation(state);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    CHECK_FALSE(restored.noteMappings.isLearnEnabled());
}

TEST_CASE("a state a host saves from its own thread holds the edits made so far and the parameters as they are now", "[state]")
{
    KitCatAudioProcessor processor;
    KitCatAudioProcessor restored;

    juce::MemoryBlock state;

    processor.noteMappings.map(60, 3);
    processor.stateCopy.handleAsyncUpdate();

    setParameter(processor, StateIdentifiers::OnsetThreshold, 2.5f);

    std::thread host([&processor, &state] { processor.getStateInformation(state); });

    host.join();

    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    CHECK(restored.noteMappings.sliceFor(60) == 3);
    CHECK(std::abs(parameterValue(restored, StateIdentifiers::OnsetThreshold) - 2.5f) < 1e-4f);
}

TEST_CASE("the tail covers the longest sound a note can start plus its fade", "[state]")
{
    KitCatAudioProcessor processor;

    setParameter(processor, StateIdentifiers::LengthMilliseconds, 2000.0f);
    setParameter(processor, StateIdentifiers::FadeMilliseconds, 10.0f);

    CHECK(std::abs(processor.getTailLengthSeconds() - 2.01) < 1e-6);
}
