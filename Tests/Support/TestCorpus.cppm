export module KitCat.TestSupport:TestCorpus;

import "JuceKit/JuceProcessor.h";
import KitCat.Analysis;
import std;

/*
    TestCorpus supplies synthetic recordings with known slice measurements so tests can exercise
    matching and playback independently of file analysis. For map navigation tests, a fixed
    arrangement of dots makes the next slice in each direction predictable.
*/

export CorpusAnalysis::Result makeTestCorpus       (int sliceCount, juce::int64 seed);
export CorpusAnalysis::Result makeSpreadTestCorpus ();
