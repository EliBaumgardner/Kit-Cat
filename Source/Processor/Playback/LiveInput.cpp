module;

#include "Libraries/JuceMacros.h"

module KitCat.Processor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

void LiveInput::prepare(double hostSampleRate) noexcept
{
    jassert(hostSampleRate > 0.0);

    const double cutoff = SliceAnalysis::antiAliasCutoffRatio * SliceAnalysis::sampleRate;

    inputStep = 1.0;

    if (hostSampleRate > 0.0) {
        inputStep = hostSampleRate / SliceAnalysis::sampleRate;
    }

    antiAlias.prepare(hostSampleRate, cutoff);

    reset();
}

void LiveInput::reset() noexcept
{
    antiAlias.reset();
    ring.fill(0.0f);

    nextPosition    = 0.0;
    previousSample  = 0.0f;
    writeIndex      = 0;
    samplesSinceHop = 0;
}

bool LiveInput::push(float sample) noexcept
{
    const float filtered = antiAlias.processSample(sample);

    bool hopCompleted = false;

    while (nextPosition <= 1.0) {
        const float interpolated = previousSample + (filtered - previousSample) * static_cast<float>(nextPosition);

        hopCompleted  = store(interpolated) || hopCompleted;
        nextPosition += inputStep;
    }

    nextPosition   -= 1.0;
    previousSample  = filtered;

    return hopCompleted;
}

const float* LiveInput::window() noexcept
{
    for (int index = 0; index < windowSize; ++index) {
        ordered[static_cast<std::size_t>(index)] = ring[static_cast<std::size_t>((writeIndex - windowSize + index) & (ringSize - 1))];
    }

    return ordered.data();
}

bool LiveInput::store(float sample) noexcept
{
    ring[static_cast<std::size_t>(writeIndex)] = sample;

    writeIndex       = (writeIndex + 1) & (ringSize - 1);
    samplesSinceHop += 1;

    if (samplesSinceHop < hopSize) {
        return false;
    }

    samplesSinceHop = 0;

    return true;
}
