#pragma once

#include "Processor/PluginProcessor.h"

// Sets a host parameter the way a host does, in its own units, so the processor reads the new
// value at its next block.
inline void setParameter(KitCatAudioProcessor& processor, const juce::Identifier& id, float value)
{
    juce::RangedAudioParameter* parameter = processor.parameters.getParameter(id.toString());

    jassert(parameter != nullptr);

    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

inline float parameterValue(KitCatAudioProcessor& processor, const juce::Identifier& id)
{
    return processor.parameters.getRawParameterValue(id.toString())->load();
}

#include <CoreFoundation/CoreFoundation.h>

#include <functional>

// Runs the message loop until done() holds or timeoutMilliseconds pass, so a test can wait for
// work CorpusLoader posts back to the message thread; returns done().
inline bool pumpMessagesUntil(const std::function<bool()>& done, int timeoutMilliseconds = 30000)
{
    const juce::uint32 deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(timeoutMilliseconds);

    while (! done() && juce::Time::getMillisecondCounter() < deadline) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);

        juce::Timer::callPendingTimersSynchronously();
    }

    return done();
}
