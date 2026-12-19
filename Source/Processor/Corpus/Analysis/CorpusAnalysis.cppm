module;

#include <flucoma/data/TensorTypes.hpp>

export module KitCat.Analysis:CorpusAnalysis;

import KitCat.Libraries;
import std;

import :CorpusIndex;
import :MapLayout;
import :SliceAnalysis;

/*
    CorpusAnalysis turns a sample, or a folder of samples, into a corpus. Its Result holds each
    file's audio at the corpus rate, the slices cut from it with their map positions, and the
    CorpusIndex live matching searches. CorpusLoader runs it on a worker thread, and the audio
    thread reads a Result only after CorpusPublisher has published it.

    analyse cuts every readable file with slicing, places the slices with layout, then calls finish,
    which builds the index and checks the Result (validate). A file that cannot be read is left out
    and named in skippedFiles rather than failing the folder. Fewer than minimumSliceCount slices is
    an error, because UMAP needs at least 7 points.

    save writes a Result as JSON and load reads one back. Loading reads each file's audio again,
    from the saved path or else from the path relative to the analysis file, refuses a file whose
    length has changed, and keeps the saved map. shouldStop is passed to every step, so a superseded
    analysis ends early with stoppedError.
*/

export class CorpusAnalysis
{
public:
    struct Result;

    [[nodiscard]] Result analyse  (const juce::File& fileOrFolder) const;
    [[nodiscard]] Result load     (const juce::File& analysisFile) const;
    [[nodiscard]] Result fromJson (const juce::var& json, const juce::File& baseFolder) const;

    void finish (Result& result) const;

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
    void sliceFiles (const juce::Array<juce::File>& found, Result& result) const;
    void layOutMap  (Result& result) const;
    void readFiles  (const juce::Array<juce::var>& files, const juce::File& baseFolder, Result& result) const;
    void readSlices (const juce::Array<juce::var>& slices, Result& result) const;

    [[nodiscard]] fluid::RealMatrix standardisedDescriptors (const Result& result) const;

    [[nodiscard]] static Slice                  readSlice    (const juce::var& slice, const juce::Array<juce::var>& mfcc);
    [[nodiscard]] static juce::String           countError   (const Result& result, const juce::File& fileOrFolder, bool foundAny);
    [[nodiscard]] static juce::String           headerError  (const juce::var& json);
    [[nodiscard]] static juce::String           sliceError   (const Result& result);
    [[nodiscard]] static juce::Array<juce::var> filesToJson  (const Result& result, const juce::File& baseFolder);
    [[nodiscard]] static juce::Array<juce::var> slicesToJson (const Result& result);
    [[nodiscard]] static bool                   isDamaged    (const Slice& slice, const Result& result, std::size_t coefficients);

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
