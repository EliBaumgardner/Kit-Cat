#include "Audio/LiveInput.h"

#include <algorithm>

void LiveInput::prepare(double hostSampleRate) noexcept
{
    jassert(hostSampleRate > 0.0);

    inputStep = hostSampleRate > 0.0 ? hostSampleRate / SliceAnalysis::sampleRate : 1.0;

    antiAlias.prepare(hostSampleRate, SliceAnalysis::antiAliasCutoffRatio * SliceAnalysis::sampleRate);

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

    // Output samples fall every inputStep input samples; nextPosition measures the next one from
    // the previous input sample (0) toward this one (1).
    while (nextPosition <= 1.0) {
        const float interpolated = previousSample + (filtered - previousSample) * static_cast<float>(nextPosition);

        hopCompleted  = store(interpolated) || hopCompleted;
        nextPosition += inputStep;
    }

    nextPosition   -= 1.0;
    previousSample  = filtered;

    return hopCompleted;
}

bool LiveInput::store(float sample) noexcept
{
    ring[static_cast<size_t>(writeIndex)] = sample;

    writeIndex       = (writeIndex + 1) & (ringSize - 1);
    samplesSinceHop += 1;

    if (samplesSinceHop < hopSize) {
        return false;
    }

    samplesSinceHop = 0;

    return true;
}

const float* LiveInput::window() noexcept
{
    for (int index = 0; index < windowSize; ++index) {
        ordered[static_cast<size_t>(index)] = ring[static_cast<size_t>((writeIndex - windowSize + index) & (ringSize - 1))];
    }

    return ordered.data();
}
