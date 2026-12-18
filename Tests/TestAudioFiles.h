#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <vector>

// A folder in the temporary directory that is deleted with everything in it at the end of a test.
struct TemporaryFolder
{
    explicit TemporaryFolder(const juce::String& name = "KitCatTests")
        : folder(juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile(name, "", false))
    {
        folder.createDirectory();
    }

    ~TemporaryFolder()
    {
        folder.deleteRecursively();
    }

    juce::File folder;
};

// Writes mono 32-bit float samples to a WAV file at the given rate; returns whether it worked.
inline bool writeWav(const juce::File& file, const std::vector<float>& samples, double sampleRate)
{
    juce::WavAudioFormat wav;

    juce::AudioBuffer<float> audio(1, static_cast<int>(samples.size()));

    std::unique_ptr<juce::OutputStream>      stream = std::make_unique<juce::FileOutputStream>(file);
    std::unique_ptr<juce::AudioFormatWriter> writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(sampleRate).withNumChannels(1).withBitsPerSample(32));

    if (writer == nullptr) {
        return false;
    }

    if (! samples.empty()) {
        audio.copyFrom(0, 0, samples.data(), audio.getNumSamples());
    }

    return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

inline std::vector<float> makeSine(double frequency, double sampleRate, int length, double amplitude = 0.5)
{
    std::vector<float> samples(static_cast<size_t>(length));

    for (int sample = 0; sample < length; ++sample) {
        samples[static_cast<size_t>(sample)] = static_cast<float>(amplitude * std::sin(2.0 * juce::MathConstants<double>::pi * frequency * sample / sampleRate));
    }

    return samples;
}

inline double rms(const std::vector<float>& samples, size_t first = 0)
{
    double sum = 0.0;

    for (size_t sample = first; sample < samples.size(); ++sample) {
        sum += static_cast<double>(samples[sample]) * samples[sample];
    }

    return samples.size() > first ? std::sqrt(sum / static_cast<double>(samples.size() - first)) : 0.0;
}
