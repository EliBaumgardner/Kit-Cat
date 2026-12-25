export module KitCat.TestSupport:TestAudioFiles;

import "JuceKit/JuceProcessor.h";
import std;

/*
    TestAudioFiles gives tests recordings with known pitch, amplitude and sample rate. Tests can
    write the samples to a WAV file to exercise the loader or measure the level of a chosen part of
    a signal, such as the steady tone after a fade.
*/

export bool              writeWav (const juce::File& file, const std::vector<float>& samples, double sampleRate);
export std::vector<float> makeSine (double frequency, double sampleRate, int length, double amplitude = 0.5);
export double            rms      (const std::vector<float>& samples, std::size_t first = 0);
