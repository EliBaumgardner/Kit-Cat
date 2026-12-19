export module KitCat.Analysis:LowPassFilter;

import KitCat.Libraries;
import std;

/*
    An 8th-order Butterworth low-pass: four biquads (RBJ's cookbook form) whose quality factors
    place their poles on the Butterworth circle. prepare sets the cutoff for a sample rate and
    resets the state; processSample runs one sample through each stage in turn, in transposed
    direct form II, and never allocates or locks, so it runs on the audio thread. A cutoff at or
    above Nyquist leaves the filter passing everything.

    SliceAnalysis::filterBothWays runs one forward and then backward over a file before lowering
    its rate, so the filter shifts no onset in time; LiveInput runs one over the live input before
    lowering it to the corpus rate.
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
