export module KitCat.TestSupport:TestCorpus;

import "JuceKit/JuceProcessor.h";
import KitCat.Analysis;
import std;

/*
    makeTestCorpus creates a synthetic recording with pitch and tone measurements for each slice.
    Tests can then run playback and matching without analysing real files. makeSpreadTestCorpus
    places eight slices at known positions so a navigation test can predict which dot an arrow key
    should reach.
*/

export CorpusAnalysis::Result makeTestCorpus       (int sliceCount, juce::int64 seed);
export CorpusAnalysis::Result makeSpreadTestCorpus ();
