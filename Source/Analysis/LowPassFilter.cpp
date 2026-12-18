#include "Analysis/LowPassFilter.h"

#include <juce_core/juce_core.h>

#include <cmath>

void LowPassFilter::prepare(double sampleRate, double cutoffHz) noexcept
{
    bypassed = ! (cutoffHz > 0.0 && cutoffHz < sampleRate / 2.0);

    if (bypassed) {
        reset();
        return;
    }

    const double angle  = 2.0 * juce::MathConstants<double>::pi * cutoffHz / sampleRate;
    const double cosine = std::cos(angle);

    for (size_t stage = 0; stage < stages.size(); ++stage) {
        const double poleAngle = juce::MathConstants<double>::pi * static_cast<double>(2 * stage + 1) / (4.0 * static_cast<double>(stages.size()));
        const double quality   = 1.0 / (2.0 * std::cos(poleAngle));
        const double alpha     = std::sin(angle) / (2.0 * quality);
        const double a0        = 1.0 + alpha;

        stages[stage] = { (1.0 - cosine) / 2.0 / a0, (1.0 - cosine) / a0, (1.0 - cosine) / 2.0 / a0, -2.0 * cosine / a0, (1.0 - alpha) / a0, 0.0, 0.0 };
    }
}

void LowPassFilter::reset() noexcept
{
    for (Stage& stage : stages) {
        stage.z1 = 0.0;
        stage.z2 = 0.0;
    }
}

float LowPassFilter::processSample(float input) noexcept
{
    double value = static_cast<double>(input);

    if (bypassed) {
        return input;
    }

    // Transposed direct form II, one stage after another.
    for (Stage& stage : stages) {
        const double output = stage.b0 * value + stage.z1;

        stage.z1 = stage.b1 * value - stage.a1 * output + stage.z2;
        stage.z2 = stage.b2 * value - stage.a2 * output;
        value    = output;
    }

    return static_cast<float>(value);
}
