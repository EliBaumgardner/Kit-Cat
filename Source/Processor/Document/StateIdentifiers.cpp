module KitCat.Processor;

import "Libraries/JuceProcessor.h";
import std;

const juce::Identifier StateIdentifiers::KitCatState { "KitCatState" };
const juce::Identifier StateIdentifiers::CorpusPath { "CorpusPath" };

const juce::Identifier StateIdentifiers::OnsetThreshold { "OnsetThreshold" };
const juce::Identifier StateIdentifiers::OnsetMetric { "OnsetMetric" };
const juce::Identifier StateIdentifiers::MinimumSliceFrames { "MinimumSliceFrames" };
const juce::Identifier StateIdentifiers::CoefficientCount { "CoefficientCount" };
const juce::Identifier StateIdentifiers::NeighbourCount { "NeighbourCount" };
const juce::Identifier StateIdentifiers::MinimumDistance { "MinimumDistance" };

const juce::Identifier StateIdentifiers::FadeMilliseconds { "FadeMilliseconds" };
const juce::Identifier StateIdentifiers::LengthMilliseconds { "LengthMilliseconds" };

const juce::Identifier StateIdentifiers::SlicingMode { "SlicingMode" };
const juce::Identifier StateIdentifiers::GrainSizeMilliseconds { "GrainSizeMilliseconds" };
const juce::Identifier StateIdentifiers::GrainHopMilliseconds { "GrainHopMilliseconds" };

const juce::Identifier StateIdentifiers::LiveMatchingEnabled { "LiveMatchingEnabled" };
const juce::Identifier StateIdentifiers::InputGateThreshold { "InputGateThreshold" };
const juce::Identifier StateIdentifiers::PitchWeight { "PitchWeight" };
const juce::Identifier StateIdentifiers::CandidateCount { "CandidateCount" };
const juce::Identifier StateIdentifiers::RepetitionPenalty { "RepetitionPenalty" };
const juce::Identifier StateIdentifiers::MidiMappings { "MidiMappings" };
const juce::Identifier StateIdentifiers::MidiLearn { "MidiLearn" };
const juce::Identifier StateIdentifiers::StateVersion { "StateVersion" };
const juce::Identifier StateIdentifiers::AnalysisData { "AnalysisData" };
const juce::Identifier StateIdentifiers::Patch { "Patch" };
const juce::Identifier StateIdentifiers::PatchName { "PatchName" };
const juce::Identifier StateIdentifiers::PatchFile { "PatchFile" };
