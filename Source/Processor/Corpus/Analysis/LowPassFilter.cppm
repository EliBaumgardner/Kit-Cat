export module KitCat.Analysis:LowPassFilter;

import "Libraries/JuceProcessor.h";
import std;

/*
    LowPassFilter is an 8th-order Butterworth low-pass. It removes what lies above the corpus's
    Nyquist frequency before audio is lowered to the corpus rate, so nothing folds back.

    SliceAnalysis::filterBothWays runs one forward and then backward over a file, so no onset moves
    in time. LiveInput runs one over the live input on the audio thread; processSample never
    allocates or locks.
*/

export class LowPassFilter
{
public:
    void prepare (double sampleRate, double cutoffHz) noexcept;
    void reset   () noexcept;

    [[nodiscard]] float processSample (float input) noexcept;

    static constexpr int stageCount = 4;

private:
    struct Stage
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
    };

    std::array<Stage, stageCount> stages;

    bool bypassed = true;
};
