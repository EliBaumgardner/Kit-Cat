export module KitCat.Processor:StateIdentifiers;

import KitCat.Libraries;
import std;

/*
    The keys of the settings ValueTree: KitCatState is its type. The keys from SlicingMode to
    LengthMilliseconds are the IDs of the host parameters (Parameters), each held in a PARAM child
    of the tree; the slicing, MFCC and map ones are read by the next analysis
    (CorpusLoader::readSettings) and the live matching and playback ones by the audio thread.
    CorpusPath, MidiMappings and MidiLearn are properties of the tree itself: CorpusPath is read by
    CorpusLoader::analyse, MidiMappings holds which slice each MIDI note plays, as text that
    NoteMappings writes and listens to, and MidiLearn whether a MIDI note maps to the selected
    slice. StateVersion and AnalysisData exist only in a saved state: the format's version
    (stateVersion), and the published corpus's analysis as JSON, so a project reopens the corpus
    it was saved with. The strings are written into every saved project, so a renamed key is lost
    from projects saved before.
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
