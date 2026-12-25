export module KitCat.TestSupport:TestProcessor;

import "JuceKit/JuceProcessor.h";
import KitCat.Analysis;
import KitCat.Processor;
import std;

/*
    setParameter lets a test use a control's normal units, such as milliseconds for a duration. It
    converts that value to the range from zero to one expected by the music application and
    reports the change through the same path as a control adjustment. parameterValue reads the
    setting back in its original units.
*/

export void  setParameter      (KitCatAudioProcessor& processor, const juce::Identifier& id, float value);
export float parameterValue    (KitCatAudioProcessor& processor, const juce::Identifier& id);
