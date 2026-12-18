#include "State/Parameters.h"
#include "Analysis/MapLayout.h"
#include "Analysis/SliceAnalysis.h"
#include "Audio/SlicePlayer.h"
#include "State/StateIdentifiers.h"

#include <algorithm>

namespace Parameters
{
namespace
{
// Ranges follow what each step accepts: SliceAnalysis::settingsError, MapLayout::settingsError,
// TargetMatcher::maximumCandidates and the player's fade, which never lasts less than a sample.
const std::array<Spec, 16> specs { {
    { StateIdentifiers::SlicingMode, "Slicing mode", Kind::Choice, 0.0f, 1.0f, 0.0f, 0, "", false },
    { StateIdentifiers::OnsetThreshold, "Onset threshold", Kind::Float, 0.0f, 10.0f, 0.5f, 2, "", false },
    { StateIdentifiers::OnsetMetric, "Onset metric", Kind::Choice, 0.0f, static_cast<float>(SliceAnalysis::onsetMetricCount - 1), 0.0f, 0, "", false },
    { StateIdentifiers::MinimumSliceFrames, "Shortest slice", Kind::Int, 1.0f, 999.0f, 2.0f, 0, "", false },
    { StateIdentifiers::GrainSizeMilliseconds, "Grain size", Kind::Float, 5.0f, 2000.0f, 60.0f, 0, " ms", false },
    { StateIdentifiers::GrainHopMilliseconds, "Grain hop", Kind::Float, 5.0f, 2000.0f, 30.0f, 0, " ms", false },
    { StateIdentifiers::CoefficientCount, "MFCC coefficients", Kind::Int, static_cast<float>(SliceAnalysis::minimumCoefficientCount),
      static_cast<float>(SliceAnalysis::maximumCoefficientCount), 13.0f, 0, "", false },
    { StateIdentifiers::NeighbourCount, "Map neighbours", Kind::Int, static_cast<float>(MapLayout::minimumNeighbourCount), 99.0f, 15.0f, 0, "", false },
    { StateIdentifiers::MinimumDistance, "Map minimum distance", Kind::Float, 0.0f, 1.0f, 0.1f, 2, "", false },
    { StateIdentifiers::LiveMatchingEnabled, "Match live input", Kind::Bool, 0.0f, 1.0f, 0.0f, 0, "", true },
    { StateIdentifiers::InputGateThreshold, "Input gate", Kind::Float, -80.0f, 0.0f, -40.0f, 1, " dB", true },
    { StateIdentifiers::PitchWeight, "Pitch weight", Kind::Float, 0.0f, 1.0f, 0.5f, 2, "", true },
    { StateIdentifiers::CandidateCount, "Variation", Kind::Int, 1.0f, 8.0f, 4.0f, 0, "", true },
    { StateIdentifiers::RepetitionPenalty, "Repetition penalty", Kind::Float, 0.0f, 1.0f, 0.5f, 2, "", true },
    { StateIdentifiers::FadeMilliseconds, "Crossfade", Kind::Float, 1.0f, 100.0f, static_cast<float>(SlicePlayer::defaultFadeMilliseconds), 0, " ms", true },
    { StateIdentifiers::LengthMilliseconds, "Slice length", Kind::Float, 0.0f, 10000.0f, 0.0f, 0, " ms", true },
} };

std::unique_ptr<juce::RangedAudioParameter> createParameter(const Spec& spec)
{
    const juce::ParameterID parameterID { spec.id.toString(), versionHint };

    switch (spec.kind) {
        case Kind::Choice:
            return std::make_unique<juce::AudioParameterChoice>(parameterID, spec.name, choicesFor(spec.id), static_cast<int>(spec.defaultValue),
                                                                juce::AudioParameterChoiceAttributes().withAutomatable(spec.automatable));
        case Kind::Int:
            return std::make_unique<juce::AudioParameterInt>(parameterID, spec.name, static_cast<int>(spec.lowest), static_cast<int>(spec.highest), static_cast<int>(spec.defaultValue),
                                                             juce::AudioParameterIntAttributes().withAutomatable(spec.automatable).withLabel(spec.suffix));
        case Kind::Bool:
            return std::make_unique<juce::AudioParameterBool>(parameterID, spec.name, spec.defaultValue > 0.5f, juce::AudioParameterBoolAttributes().withAutomatable(spec.automatable));
        case Kind::Float:
            break;
    }

    return std::make_unique<juce::AudioParameterFloat>(parameterID, spec.name, juce::NormalisableRange<float>(spec.lowest, spec.highest), spec.defaultValue,
                                                       juce::AudioParameterFloatAttributes().withAutomatable(spec.automatable).withLabel(juce::String(spec.suffix).trim()));
}
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const Spec& spec : specs) {
        layout.add(createParameter(spec));
    }

    return layout;
}

const Spec& find(const juce::Identifier& id)
{
    const auto found = std::find_if(specs.begin(), specs.end(), [&id](const Spec& spec) { return spec.id == id; });

    jassert(found != specs.end());

    return found != specs.end() ? *found : specs.front();
}

juce::StringArray choicesFor(const juce::Identifier& id)
{
    juce::StringArray choices;

    if (id == StateIdentifiers::SlicingMode) {
        choices.addArray({ "Onset", "Granular" });
    }

    if (id == StateIdentifiers::OnsetMetric) {
        for (const char* name : SliceAnalysis::onsetMetricNames) {
            choices.add(name);
        }
    }

    return choices;
}

juce::ValueTree parameterTree(const juce::ValueTree& state, const juce::Identifier& id)
{
    return state.getChildWithProperty(idProperty, id.toString());
}

const std::array<Spec, 16>& all()
{
    return specs;
}
}
