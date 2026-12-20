export module KitCat.Processor:StateIdentifiers;

import "Libraries/JuceProcessor.h";
import std;

/*
    StateIdentifiers names every key of Kit-Cat's saved state, the settings tree of type
    KitCatState. Each host parameter's ID names a PARAM child of the tree (see Parameters).
    CorpusPath, MidiMappings and MidiLearn are properties of the tree itself. StateVersion and
    AnalysisData exist only in a saved state: the format version and the published corpus's analysis
    as JSON. A saved state also holds a Patch child, whose PatchName and PatchFile name the patch
    file it belongs to (see PatchFiles).

    Every saved project contains these strings, so renaming a key loses its value from projects
    saved before.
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
    static const juce::Identifier Patch;
    static const juce::Identifier PatchName;
    static const juce::Identifier PatchFile;

    static constexpr int stateVersion = 2;
};
