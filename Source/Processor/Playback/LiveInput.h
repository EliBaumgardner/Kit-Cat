#pragma once

#include "Processor/Corpus/Analysis/LowPassFilter.h"
#include "Processor/Corpus/Analysis/SliceAnalysis.h"
#include "Processor/Playback/TargetAnalyser.h"

#include <array>

/*
    The live input on its way to TargetAnalyser, at the corpus rate whatever the host's: push takes
    one host-rate sample, low-passes it below the corpus's Nyquist frequency when the host rate is
    higher, resamples it to SliceAnalysis::sampleRate by linear interpolation, and keeps the
    resampled samples in a ring. Output samples fall every inputStep input samples; nextPosition
    measures the next one from the previous input sample (0) toward this one (1). It returns true
    when a hop has completed, every hopSize corpus-rate samples. window then copies the last
    windowSize samples, oldest first, into a buffer it owns.

    prepare sets the host rate and resets; reset fills the ring with silence and clears the filter
    and the hop count, so no input from before it reaches a window after it. Neither push, window
    nor reset allocates or locks, so they run on the audio thread.

    KitCatAudioProcessor prepares it in prepareToPlay, resets it when live matching is turned on,
    and pushes every input sample while live matching is on, analysing each completed hop.
*/

class LiveInput
{
public:
    void prepare (double hostSampleRate) noexcept;
    void reset   () noexcept;

    [[nodiscard]] bool push (float sample) noexcept;

    [[nodiscard]] const float* window () noexcept;

    static constexpr int windowSize = TargetAnalyser::defaultWindowSize;
    static constexpr int hopSize    = TargetAnalyser::defaultHopSize;
    static constexpr int ringSize   = 2 * windowSize;

private:
    [[nodiscard]] bool store (float sample) noexcept;

    LowPassFilter antiAlias;

    std::array<float, ringSize>   ring {};
    std::array<float, windowSize> ordered {};

    double inputStep    = 1.0;
    double nextPosition = 0.0;

    float previousSample = 0.0f;

    int writeIndex      = 0;
    int samplesSinceHop = 0;

    static_assert((ringSize & (ringSize - 1)) == 0, "the ring is indexed with a mask");
};
