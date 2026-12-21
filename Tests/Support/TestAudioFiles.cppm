export module KitCat.TestSupport:TestAudioFiles;

import "Libraries/JuceProcessor.h";
import std;

/*
    Audio files and signals for tests. TemporaryFolder is a folder in the temporary directory that
    is deleted with everything in it at the end of a test; its name ends in a fresh id, so tests
    running at the same time never share one. writeWav writes mono 32-bit float
    samples to a WAV file at the given rate and returns whether it worked. makeSine makes length
    samples of a sine, and rms measures the level of samples from first to the end (0 when there
    are none).
*/

export struct TemporaryFolder
{
    explicit TemporaryFolder(const juce::String& name = "KitCatTests");
    ~TemporaryFolder();

    juce::File folder;
};

export bool              writeWav (const juce::File& file, const std::vector<float>& samples, double sampleRate);
export std::vector<float> makeSine (double frequency, double sampleRate, int length, double amplitude = 0.5);
export double            rms      (const std::vector<float>& samples, std::size_t first = 0);
