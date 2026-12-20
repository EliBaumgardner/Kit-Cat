export module KitCat.Processor:LiveInput;

import "Libraries/JuceProcessor.h";
import KitCat.Analysis;
import std;

import :TargetAnalyser;

/*
    LiveInput brings the live input to the corpus rate for TargetAnalyser, whatever the host rate
    is. push takes one host-rate sample, low-passes it when the host rate is higher, resamples it
    into a ring, and returns true each time a hop of hopSize corpus-rate samples completes. window
    then copies the last windowSize samples, oldest first.

    KitCatAudioProcessor calls reset when live matching is turned on, so no input from before
    reaches a window. push, window and reset never allocate or lock, so they run on the audio
    thread.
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
