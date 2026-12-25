import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import KitCat.Analysis;
import KitCat.TestSupport;
import std;

namespace
{
const std::function<bool()> neverStop = [] { return false; };
}

TEST_CASE("the default analysis settings are accepted and each out-of-range one is refused", "[slicing]")
{
    CHECK(SliceAnalysis().settingsError().isEmpty());
    CHECK(CorpusAnalysis().settingsError().isEmpty());

    SliceAnalysis tooManyCoefficients;
    SliceAnalysis tooFewCoefficients;
    SliceAnalysis unknownMetric;
    SliceAnalysis noHop;
    SliceAnalysis notANumber;

    tooManyCoefficients.coefficientCount = SliceAnalysis::maximumCoefficientCount + 1;
    tooFewCoefficients.coefficientCount  = SliceAnalysis::minimumCoefficientCount - 1;
    unknownMetric.onsetMetric            = static_cast<SliceAnalysis::OnsetMetric>(SliceAnalysis::onsetMetricCount);
    noHop.hopSize                        = 0;
    notANumber.threshold                 = std::numeric_limits<double>::quiet_NaN();

    CHECK(tooManyCoefficients.settingsError().isNotEmpty());
    CHECK(tooFewCoefficients.settingsError().isNotEmpty());
    CHECK(unknownMetric.settingsError().isNotEmpty());
    CHECK(noHop.settingsError().isNotEmpty());
    CHECK(notANumber.settingsError().isNotEmpty());
    CHECK(tooManyCoefficients.analyseSamples(makeSine(440.0, 44100.0, 44100), neverStop).error.isNotEmpty());

    CorpusAnalysis badLayout;

    badLayout.layout.neighbourCount = 1;

    CHECK(badLayout.settingsError().isNotEmpty());
}

TEST_CASE("granular slicing cuts a second of audio into grains of the set size and hop", "[slicing]")
{
    SliceAnalysis slicing;

    slicing.slicingMode           = SliceAnalysis::SlicingMode::Granular;
    slicing.grainSizeMilliseconds = 100.0;
    slicing.grainHopMilliseconds  = 50.0;

    const SliceAnalysis::Result result = slicing.analyseSamples(makeSine(440.0, SliceAnalysis::sampleRate, 44100), neverStop);

    REQUIRE(result.error.isEmpty());
    CHECK(result.slices.size() >= 17);
    CHECK(result.slices.size() <= 20);

    for (const SliceAnalysis::Slice& slice : result.slices) {
        CHECK(slice.startSample >= 0);
        CHECK(slice.endSample <= result.lengthInSamples);
        CHECK(slice.endSample > slice.startSample);
        CHECK(slice.meanMfcc.size() == static_cast<std::size_t>(slicing.coefficientCount));
        CHECK(slice.pitch > 400.0);
        CHECK(slice.pitch < 480.0);
    }
}

TEST_CASE("onset slicing finds a slice at each burst of a burst train", "[slicing]")
{
    constexpr int burstSpacing = 11025;
    constexpr int burstCount   = 8;
    constexpr int burstLength  = 2000;

    std::vector<float> samples(static_cast<std::size_t>(burstSpacing * burstCount), 0.0f);

    juce::Random random(3);

    for (int burst = 0; burst < burstCount; ++burst) {
        for (int sample = 0; sample < burstLength; ++sample) {
            samples[static_cast<std::size_t>(burst * burstSpacing + sample)] = (random.nextFloat() * 2.0f - 1.0f) * std::exp(-sample / 400.0f);
        }
    }

    const SliceAnalysis::Result result = SliceAnalysis().analyseSamples(std::move(samples), neverStop);

    REQUIRE(result.error.isEmpty());
    CHECK(result.slices.size() >= static_cast<std::size_t>(burstCount - 1));
    CHECK(result.slices.size() <= static_cast<std::size_t>(burstCount + 1));
}

TEST_CASE("an analysis asked to stop returns the stopped error", "[slicing]")
{
    const SliceAnalysis::Result result = SliceAnalysis().analyseSamples(makeSine(440.0, 44100.0, 44100), [] { return true; });

    CHECK(result.error == SliceAnalysis::stoppedError);
}

TEST_CASE("a 48 kHz file is resampled to the corpus rate at the same length in time and level", "[slicing]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File file = temporary.folder.getChildFile("tone.wav");

    REQUIRE(writeWav(file, makeSine(1000.0, 48000.0, 48000), 48000.0));

    SliceAnalysis::Result result;

    SliceAnalysis().readMonoSamples(file, result, neverStop);

    REQUIRE(result.error.isEmpty());
    CHECK(std::abs(result.lengthInSamples - 44100) <= 1);
    CHECK(std::abs(rms(result.samples, 1000) - 0.5 / std::sqrt(2.0)) < 0.01);
}

TEST_CASE("a tone above the corpus rate's Nyquist frequency is filtered out instead of folding back", "[slicing]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File file = temporary.folder.getChildFile("ultrasonic.wav");

    REQUIRE(writeWav(file, makeSine(30000.0, 96000.0, 96000), 96000.0));

    SliceAnalysis::Result result;

    SliceAnalysis().readMonoSamples(file, result, neverStop);

    REQUIRE(result.error.isEmpty());
    CHECK(rms(result.samples, 2000) < 0.01);
}

TEST_CASE("a file whose length no longer matches the expected length is refused before it is read", "[slicing]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File file = temporary.folder.getChildFile("tone.wav");

    REQUIRE(writeWav(file, makeSine(1000.0, 44100.0, 44100), 44100.0));

    SliceAnalysis::Result result;

    SliceAnalysis().readMonoSamples(file, result, neverStop, 22050);

    CHECK(result.error == file.getFileName() + SliceAnalysis::changedSuffix);
    CHECK(result.samples.empty());
}
