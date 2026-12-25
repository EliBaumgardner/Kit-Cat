export module KitCat.Analysis:LowPassFilter;

import "JuceKit/JuceProcessor.h";
import std;

/*
    LowPassFilter removes frequencies that would masquerade as lower tones when Kit-Cat reduces a
    signal's sample rate. File analysis can filter forwards and backwards to cancel the timing
    shift. Live input can only use samples that have already arrived.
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
