export module KitCat.Analysis:LowPassFilter;

import "JuceKit/JuceProcessor.h";
import std;

/*
    LowPassFilter removes high frequencies before reducing the sample rate. Otherwise they could
    reappear as lower tones. For a recording, SliceAnalysis filters in both directions to cancel
    the small timing shift a single pass can introduce. LiveInput can only filter forwards because
    the next samples have not arrived.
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
