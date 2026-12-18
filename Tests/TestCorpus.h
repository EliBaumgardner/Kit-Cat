#pragma once

#include "Analysis/CorpusAnalysis.h"

CorpusAnalysis::Result makeTestCorpus (int sliceCount, juce::int64 seed);

// Eight slices of makeTestCorpus(8, 42) moved to fixed, well separated map positions, so a test
// knows which slice lies in which direction and where each dot is drawn:
//   0 (0.5, 0.5) the middle      1 (0.9, 0.5) right       2 (0.1, 0.5) left
//   3 (0.5, 0.9) up              4 (0.5, 0.1) down        5 (0.75, 0.55) between 0 and 1
//   6 (0.2, 0.85) up and left    7 (0.85, 0.15) down and right
CorpusAnalysis::Result makeSpreadTestCorpus ();
