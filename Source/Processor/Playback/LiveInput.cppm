export module KitCat.Processor:LiveInput;

import "JuceKit/JuceProcessor.h";
import KitCat.Analysis;
import std;

import :TargetAnalyser;

/*
    LiveInput converts the incoming audio to the sample rate used for the recordings. A fixed
    number of samples then represents the same length of time in both signals. push reports when
    another group of samples is ready for comparison. Resetting when matching starts keeps earlier
    audio out of the first result.
*/

export class LiveInput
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
