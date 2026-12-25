export module KitCat.TestSupport:TestProcessor;

import "JuceKit/JuceProcessor.h";
import KitCat.Analysis;
import KitCat.Processor;
import std;

/*
    TestProcessor lets tests change a Kit-Cat parameter through the host interface while expressing
    the expected result in the control's own units. A test can set and read a duration in
    milliseconds even though the host sends a value between zero and one.
*/

export void  setParameter      (KitCatAudioProcessor& processor, const juce::Identifier& id, float value);
export float parameterValue    (KitCatAudioProcessor& processor, const juce::Identifier& id);
