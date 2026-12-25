export module KitCat.Processor:StateIdentifiers;

import "JuceKit/JuceProcessor.h";
import std;

/*
    StateIdentifiers defines the names Kit-Cat uses to recognise settings, MIDI assignments and
    saved analysis when reopening a project. These names are part of the file format. Changing one
    without reading its old spelling can make an existing project lose a setting.
*/

export class StateIdentifiers
{
public:
    static const juce::Identifier KitCatState;
    static const juce::Identifier CorpusPath;
    static const juce::Identifier OnsetThreshold;
    static const juce::Identifier OnsetMetric;
    static const juce::Identifier MinimumSliceFrames;
    static const juce::Identifier CoefficientCount;
    static const juce::Identifier NeighbourCount;
    static const juce::Identifier MinimumDistance;
    static const juce::Identifier FadeMilliseconds;
    static const juce::Identifier LengthMilliseconds;
    static const juce::Identifier SlicingMode;
    static const juce::Identifier GrainSizeMilliseconds;
    static const juce::Identifier GrainHopMilliseconds;
    static const juce::Identifier LiveMatchingEnabled;
    static const juce::Identifier InputGateThreshold;
    static const juce::Identifier PitchWeight;
    static const juce::Identifier CandidateCount;
    static const juce::Identifier RepetitionPenalty;
    static const juce::Identifier MidiMappings;
    static const juce::Identifier MidiLearn;
    static const juce::Identifier StateVersion;
    static const juce::Identifier AnalysisData;

    static constexpr int stateVersion = 2;
};
