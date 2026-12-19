module;

#include "Libraries/JuceMacros.h"
#include <CoreFoundation/CoreFoundation.h>

module KitCat.TestSupport;

import KitCat.Analysis;
import KitCat.Processor;
import KitCat.Libraries;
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

bool pumpMessagesUntil(const std::function<bool()>& done, int timeoutMilliseconds)
{
    const juce::uint32 deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(timeoutMilliseconds);

    constexpr CFTimeInterval slice = 0.01;

    while (! done() && juce::Time::getMillisecondCounter() < deadline) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, slice, true);

        juce::Timer::callPendingTimersSynchronously();
    }

    return done();
}
