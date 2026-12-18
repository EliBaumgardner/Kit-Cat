#pragma once

#include "Analysis/CorpusIndex.h"
#include "Analysis/MapLayout.h"
#include "Analysis/SliceAnalysis.h"

#include <juce_graphics/juce_graphics.h>

#include <cstdint>
#include <functional>
#include <vector>

/*
    The analysis of a corpus (a sample, or a folder of samples searched through its subfolders) and
    the Result it produces. A Result holds the audio files it read, each file's samples as mono at
    sampleRate, and the slices cut from them; each Slice names its file, its span and sound
    (SliceAnalysis::Slice) and its map position, 0 to 1 on each axis. skippedFiles lists the files
    in the folder that could not be read and were left out. index is the CorpusIndex live matching
    searches. error is empty unless something failed.

    analyse checks the settings, finds the audio files (findAudioFiles: hidden files such as macOS
    "._" files left out, symbolic links followed but never round a loop), cuts every readable file
    with slicing, places the slices with layout, then calls buildIndex; fewer than
    minimumSliceCount slices is an error. load reads a saved analysis file and fromJson rebuilds a
    Result from its JSON: it reads the audio again, from the saved path or else the one relative
    to baseFolder, refuses a file whose length changed, keeps the saved map positions and calls
    buildIndex. toJson and save write one. validate checks every rule a Result must keep before
    the audio thread may read it, and both analyse and fromJson end with it. When shouldStop
    answers true, the analysis ends with stoppedError.

    CorpusLoader runs analyse and fromJson on its worker thread and publishes the Result through
    CorpusPublisher, after which nothing changes it. KitCatProbe runs analyse from the command line.
*/

class CorpusAnalysis
{
public:
    struct Result;

    [[nodiscard]] Result analyse  (const juce::File& fileOrFolder) const;
    [[nodiscard]] Result load     (const juce::File& analysisFile) const;
    [[nodiscard]] Result fromJson (const juce::var& json, const juce::File& baseFolder) const;

    void buildIndex (Result& result) const;

    [[nodiscard]] juce::Array<juce::File> findAudioFiles (const juce::File& fileOrFolder) const;

    [[nodiscard]] juce::String settingsError () const;

    [[nodiscard]] static juce::String validate (const Result& result);
    [[nodiscard]] static juce::var    toJson   (const Result& result, const juce::File& baseFolder);
    [[nodiscard]] static juce::String save     (const Result& result, const juce::File& analysisFile);

    struct Slice
    {
        int fileIndex = 0;

        SliceAnalysis::Slice sound;

        juce::Point<float> position;
    };

    struct Result
    {
        juce::String error;

        juce::File source;

        double sampleRate = SliceAnalysis::sampleRate;

        std::uint64_t generation = 0;

        juce::Array<juce::File> files;
        juce::Array<juce::File> skippedFiles;

        std::vector<std::vector<float>> fileSamples;
        std::vector<Slice>              slices;

        CorpusIndex index;
    };

    SliceAnalysis slicing;

    MapLayout layout;

    std::function<bool()> shouldStop = [] { return false; };

    static constexpr int minimumSliceCount   = 7;
    static constexpr int analysisFileVersion = 1;

    static constexpr juce::int64 maximumAnalysisFileSize = 256 * 1024 * 1024;

    static constexpr const char* audioFilePattern    = "*.wav;*.aif;*.aiff;*.flac;*.mp3";
    static constexpr const char* analysisFilePattern = "*.json";

    static constexpr juce::Point<float> mapCentre { 0.5f, 0.5f };

private:
    void layOutMap  (Result& result) const;
    void readFiles  (const juce::Array<juce::var>& files, const juce::File& baseFolder, Result& result) const;
    void readSlices (const juce::Array<juce::var>& slices, Result& result) const;

    [[nodiscard]] static juce::String sliceError (const Result& result);

    static constexpr const char* versionKey         = "version";
    static constexpr const char* sampleRateKey      = "sampleRate";
    static constexpr const char* sourceKey          = "source";
    static constexpr const char* relativeSourceKey  = "relativeSource";
    static constexpr const char* filesKey           = "files";
    static constexpr const char* slicesKey          = "slices";
    static constexpr const char* pathKey            = "path";
    static constexpr const char* relativePathKey    = "relativePath";
    static constexpr const char* lengthKey          = "length";
    static constexpr const char* fileKey            = "file";
    static constexpr const char* startKey           = "start";
    static constexpr const char* endKey             = "end";
    static constexpr const char* xKey               = "x";
    static constexpr const char* yKey               = "y";
    static constexpr const char* pitchKey           = "pitch";
    static constexpr const char* pitchConfidenceKey = "pitchConfidence";
    static constexpr const char* mfccKey            = "mfcc";

    static constexpr const char* damagedError = "The analysis is damaged";
};
