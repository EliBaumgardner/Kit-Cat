module KitCat.TestSupport;

import "Libraries/JuceProcessor.h";
import std;

TemporaryFolder::TemporaryFolder(const juce::String& name)
    : folder(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(name + "-" + juce::Uuid().toString()))
{
    folder.createDirectory();
}

TemporaryFolder::~TemporaryFolder()
{
    folder.deleteRecursively();
}

bool writeWav(const juce::File& file, const std::vector<float>& samples, double sampleRate)
{
    constexpr int bitsPerSample = 32;

    juce::WavAudioFormat wav;

    juce::AudioBuffer<float> audio(1, static_cast<int>(samples.size()));

    const juce::AudioFormatWriterOptions options = juce::AudioFormatWriterOptions().withSampleRate(sampleRate).withNumChannels(1).withBitsPerSample(bitsPerSample);

    std::unique_ptr<juce::OutputStream>      stream = std::make_unique<juce::FileOutputStream>(file);
    std::unique_ptr<juce::AudioFormatWriter> writer = wav.createWriterFor(stream, options);

    if (writer == nullptr) {
        return false;
    }

    if (! samples.empty()) {
        audio.copyFrom(0, 0, samples.data(), audio.getNumSamples());
    }

    return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

std::vector<float> makeSine(double frequency, double sampleRate, int length, double amplitude)
{
    const double step = juce::MathConstants<double>::twoPi * frequency / sampleRate;

    std::vector<float> samples(static_cast<std::size_t>(length));

    for (int sample = 0; sample < length; ++sample) {
        samples[static_cast<std::size_t>(sample)] = static_cast<float>(amplitude * std::sin(step * sample));
    }

    return samples;
}

double rms(const std::vector<float>& samples, std::size_t first)
{
    double sum = 0.0;

    if (samples.size() <= first) {
        return 0.0;
    }

    for (std::size_t sample = first; sample < samples.size(); ++sample) {
        sum += static_cast<double>(samples[sample]) * samples[sample];
    }

    return std::sqrt(sum / static_cast<double>(samples.size() - first));
}
