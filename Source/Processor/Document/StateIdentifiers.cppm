export module KitCat.Processor:StateIdentifiers;

import "JuceKit/JuceProcessor.h";
import std;

/*
    StateIdentifiers names the fields in a saved Kit-Cat project. Each control exposed to the
    music application has its own entry. The path to the recordings and the list of key
    assignments are stored on the settings tree itself. If a field moves or changes spelling, the
    loader must still know where older projects saved it.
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
