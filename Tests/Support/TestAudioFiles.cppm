export module KitCat.TestSupport:TestAudioFiles;

import "JuceKit/JuceProcessor.h";
import std;

/*
    TestAudioFiles generates signals and writes mono WAV files so tests can control pitch, volume
    and sample rate. rms measures the average signal level from a chosen sample to the end.
    Skipping the beginning lets a test measure the steady part of a sound after it has faded in.
*/

export bool              writeWav (const juce::File& file, const std::vector<float>& samples, double sampleRate);
export std::vector<float> makeSine (double frequency, double sampleRate, int length, double amplitude = 0.5);
export double            rms      (const std::vector<float>& samples, std::size_t first = 0);
