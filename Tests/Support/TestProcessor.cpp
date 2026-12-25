module KitCat.TestSupport;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import KitCat.Analysis;
import KitCat.Processor;
import std;

void setParameter(KitCatAudioProcessor& processor, const juce::Identifier& id, float value)
{
    juce::RangedAudioParameter* parameter = processor.parameters.getParameter(id.toString());

    jassert(parameter != nullptr);

    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

float parameterValue(KitCatAudioProcessor& processor, const juce::Identifier& id)
{
    return processor.parameters.getRawParameterValue(id.toString())->load();
}
