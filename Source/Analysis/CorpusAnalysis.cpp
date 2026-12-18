#include "Analysis/CorpusAnalysis.h"

#include <flucoma/algorithms/public/Normalization.hpp>
#include <flucoma/algorithms/public/Standardization.hpp>
#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/TensorTypes.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
bool isFinite(const juce::var& value)
{
    return (value.isInt() || value.isInt64() || value.isDouble()) && std::isfinite(static_cast<double>(value));
}

juce::int64 readSample(const juce::var& value)
{
    if (! isFinite(value)) {
        return -1;
    }

    return static_cast<juce::int64>(value);
}
}

CorpusAnalysis::Result CorpusAnalysis::analyse(const juce::File& fileOrFolder) const
{
    Result result;

    result.source = fileOrFolder;
    result.error  = settingsError();

    if (result.error.isNotEmpty()) {
        return result;
    }

    if (! fileOrFolder.exists()) {
        result.error = fileOrFolder.getFileName() + " is no longer at " + fileOrFolder.getParentDirectory().getFullPathName() + ". Load it from where it is now.";
        return result;
    }

    const juce::Array<juce::File> found = findAudioFiles(fileOrFolder);

    if (shouldStop()) {
        result.error = SliceAnalysis::stoppedError;
        return result;
    }

    for (const juce::File& file : found) {
        SliceAnalysis::Result fileResult = slicing.analyse(file, shouldStop);

        if (shouldStop()) {
            result.error = SliceAnalysis::stoppedError;
            return result;
        }

        // One unreadable file is left out and named rather than failing the whole folder.
        if (fileResult.error.isNotEmpty()) {
            result.skippedFiles.add(file);
            continue;
        }

        const int fileIndex = result.files.size();

        result.files.add(file);
        result.fileSamples.push_back(std::move(fileResult.samples));

        for (SliceAnalysis::Slice& sound : fileResult.slices) {
            result.slices.push_back({ fileIndex, std::move(sound), {} });
        }
    }

    if (result.files.isEmpty()) {
        result.error = (found.isEmpty() ? "No audio files in " : "No readable audio files in ") + fileOrFolder.getFullPathName();
        return result;
    }

    if (static_cast<int>(result.slices.size()) < minimumSliceCount) {
        result.error = "Only " + juce::String(static_cast<int>(result.slices.size())) + " slices; the map needs at least " + juce::String(minimumSliceCount);
        return result;
    }

    layOutMap(result);

    if (result.error.isNotEmpty()) {
        return result;
    }

    buildIndex(result);

    result.error = validate(result);

    return result;
}

CorpusAnalysis::Result CorpusAnalysis::load(const juce::File& analysisFile) const
{
    juce::var json;

    Result result;

    if (analysisFile.getSize() > maximumAnalysisFileSize || juce::JSON::parse(analysisFile.loadFileAsString(), json).failed()) {
        result.error = analysisFile.getFileName() + " is not a Kit-Cat analysis";
        return result;
    }

    return fromJson(json, analysisFile.getParentDirectory());
}

CorpusAnalysis::Result CorpusAnalysis::fromJson(const juce::var& json, const juce::File& baseFolder) const
{
    const juce::Array<juce::var>* files  = json[filesKey].getArray();
    const juce::Array<juce::var>* slices = json[slicesKey].getArray();

    Result result;

    if (files == nullptr || slices == nullptr || ! isFinite(json[versionKey]) || static_cast<int>(json[versionKey]) != analysisFileVersion) {
        result.error = "This is not a Kit-Cat analysis";
        return result;
    }

    // The corpus rate is fixed; a file naming another is refused before it can size any buffer.
    if (! isFinite(json[sampleRateKey]) || static_cast<double>(json[sampleRateKey]) != SliceAnalysis::sampleRate) {
        result.error = "The analysis was made at a sample rate Kit-Cat does not use";
        return result;
    }

    result.source = juce::File::createFileWithoutCheckingPath(json[sourceKey].toString());

    if (! result.source.exists() && json.hasProperty(relativeSourceKey)) {
        result.source = baseFolder.getChildFile(json[relativeSourceKey].toString());
    }

    readFiles(*files, baseFolder, result);

    if (result.error.isEmpty()) {
        readSlices(*slices, result);
    }

    if (result.error.isNotEmpty()) {
        return result;
    }

    buildIndex(result);

    result.error = validate(result);

    return result;
}

void CorpusAnalysis::buildIndex(Result& result) const
{
    result.index.build(result.slices.size(), [&result](size_t slice) -> const SliceAnalysis::Slice& { return result.slices[slice].sound; }, slicing.minimumFrequency);
}

juce::Array<juce::File> CorpusAnalysis::findAudioFiles(const juce::File& fileOrFolder) const
{
    juce::Array<juce::File> files;

    if (fileOrFolder.existsAsFile()) {
        files.add(fileOrFolder);
        return files;
    }

    // Hidden files (macOS "._" resource forks among them) are left out; a link loop is entered once.
    for (const juce::DirectoryEntry& entry : juce::RangedDirectoryIterator(fileOrFolder, true, audioFilePattern, juce::File::findFiles, juce::File::FollowSymlinks::noCycles)) {
        const juce::File file = entry.getFile();

        if (shouldStop()) {
            return {};
        }

        if (entry.isHidden() || file.getFileName().startsWith("._")) {
            continue;
        }

        files.addIfNotAlreadyThere(file.getLinkedTarget());
    }

    files.sort();

    return files;
}

juce::String CorpusAnalysis::settingsError() const
{
    const juce::String slicingError = slicing.settingsError();

    if (slicingError.isNotEmpty()) {
        return slicingError;
    }

    return layout.settingsError();
}

juce::String CorpusAnalysis::validate(const Result& result)
{
    const juce::String error = sliceError(result);

    if (error.isNotEmpty()) {
        return error;
    }

    if (result.index.empty() || result.index.coefficientCount() != result.slices.front().sound.meanMfcc.size()) {
        return damagedError;
    }

    return {};
}

juce::String CorpusAnalysis::sliceError(const Result& result)
{
    const size_t fileCount = static_cast<size_t>(result.files.size());

    if (result.sampleRate != SliceAnalysis::sampleRate || result.fileSamples.size() != fileCount) {
        return damagedError;
    }

    if (result.slices.size() < static_cast<size_t>(minimumSliceCount)) {
        return "Only " + juce::String(static_cast<int>(result.slices.size())) + " slices; the map needs at least " + juce::String(minimumSliceCount);
    }

    const size_t coefficients = result.slices.front().sound.meanMfcc.size();

    if (coefficients < static_cast<size_t>(SliceAnalysis::minimumCoefficientCount) || coefficients > static_cast<size_t>(SliceAnalysis::maximumCoefficientCount)) {
        return "The analysis must have between " + juce::String(SliceAnalysis::minimumCoefficientCount) + " and " + juce::String(SliceAnalysis::maximumCoefficientCount)
             + " MFCCs";
    }

    for (const Slice& slice : result.slices) {
        const auto finite = [](double value) { return std::isfinite(value); };

        if (slice.fileIndex < 0 || static_cast<size_t>(slice.fileIndex) >= fileCount || slice.sound.meanMfcc.size() != coefficients) {
            return damagedError;
        }

        const juce::int64 fileLength = static_cast<juce::int64>(result.fileSamples[static_cast<size_t>(slice.fileIndex)].size());

        if (slice.sound.startSample < 0 || slice.sound.startSample >= slice.sound.endSample || slice.sound.endSample > fileLength) {
            return damagedError;
        }

        if (! std::all_of(slice.sound.meanMfcc.begin(), slice.sound.meanMfcc.end(), finite) || ! finite(slice.sound.pitch) || ! finite(slice.sound.pitchConfidence)) {
            return damagedError;
        }

        if (! (slice.position.x >= 0.0f && slice.position.x <= 1.0f && slice.position.y >= 0.0f && slice.position.y <= 1.0f)) {
            return damagedError;
        }
    }

    return {};
}

juce::var CorpusAnalysis::toJson(const Result& result, const juce::File& baseFolder)
{
    juce::DynamicObject::Ptr json = new juce::DynamicObject();

    juce::Array<juce::var> files;
    juce::Array<juce::var> slices;

    for (int fileIndex = 0; fileIndex < result.files.size(); ++fileIndex) {
        juce::DynamicObject::Ptr file = new juce::DynamicObject();

        const juce::int64 length = static_cast<juce::int64>(result.fileSamples[static_cast<size_t>(fileIndex)].size());

        file->setProperty(pathKey, result.files[fileIndex].getFullPathName());
        file->setProperty(relativePathKey, result.files[fileIndex].getRelativePathFrom(baseFolder));
        file->setProperty(lengthKey, length);

        files.add(file.get());
    }

    for (const Slice& slice : result.slices) {
        juce::DynamicObject::Ptr entry = new juce::DynamicObject();

        juce::Array<juce::var> mfcc;

        for (const double coefficient : slice.sound.meanMfcc) {
            mfcc.add(coefficient);
        }

        entry->setProperty(fileKey, slice.fileIndex);
        entry->setProperty(startKey, slice.sound.startSample);
        entry->setProperty(endKey, slice.sound.endSample);
        entry->setProperty(xKey, slice.position.x);
        entry->setProperty(yKey, slice.position.y);
        entry->setProperty(pitchKey, slice.sound.pitch);
        entry->setProperty(pitchConfidenceKey, slice.sound.pitchConfidence);
        entry->setProperty(mfccKey, mfcc);

        slices.add(entry.get());
    }

    json->setProperty(versionKey, analysisFileVersion);
    json->setProperty(sampleRateKey, result.sampleRate);
    json->setProperty(sourceKey, result.source.getFullPathName());
    json->setProperty(relativeSourceKey, result.source.getRelativePathFrom(baseFolder));
    json->setProperty(filesKey, files);
    json->setProperty(slicesKey, slices);

    return json.get();
}

juce::String CorpusAnalysis::save(const Result& result, const juce::File& analysisFile)
{
    const juce::var json = toJson(result, analysisFile.getParentDirectory());

    if (! analysisFile.replaceWithText(juce::JSON::toString(json, false, std::numeric_limits<double>::max_digits10))) {
        return "Could not write " + analysisFile.getFullPathName();
    }

    return {};
}

void CorpusAnalysis::layOutMap(Result& result) const
{
    const fluid::index sliceCount       = static_cast<fluid::index>(result.slices.size());
    const fluid::index coefficientCount = slicing.coefficientCount;

    fluid::FluidTensor<std::string, 1> ids(sliceCount);

    fluid::RealMatrix descriptors(sliceCount, coefficientCount);
    fluid::RealMatrix scaled(sliceCount, coefficientCount);
    fluid::RealMatrix embedding;
    fluid::RealMatrix positions(sliceCount, 2);

    fluid::algorithm::Standardization standardization;

    MapLayout::DataSet scaledSet;

    fluid::algorithm::Normalization normalization;

    for (fluid::index slice = 0; slice < sliceCount; ++slice) {
        ids(slice) = std::to_string(slice);

        for (fluid::index coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            descriptors(slice, coefficient) = result.slices[static_cast<size_t>(slice)].sound.meanMfcc[static_cast<size_t>(coefficient)];
        }
    }

    standardization.init(descriptors);
    standardization.process(descriptors, scaled);

    scaledSet = MapLayout::DataSet(ids, scaled);
    embedding = layout.train(scaledSet, shouldStop);

    if (shouldStop()) {
        result.error = SliceAnalysis::stoppedError;
        return;
    }

    normalization.init(0.0, 1.0, embedding);
    normalization.process(embedding, positions);

    for (fluid::index slice = 0; slice < sliceCount; ++slice) {
        result.slices[static_cast<size_t>(slice)].position = { static_cast<float>(positions(slice, 0)), static_cast<float>(positions(slice, 1)) };
    }
}

void CorpusAnalysis::readFiles(const juce::Array<juce::var>& files, const juce::File& baseFolder, Result& result) const
{
    for (const juce::var& file : files) {
        juce::File audioFile = juce::File::createFileWithoutCheckingPath(file[pathKey].toString());

        const juce::int64 expectedLength = readSample(file[lengthKey]);

        SliceAnalysis::Result fileResult;

        if (shouldStop()) {
            result.error = SliceAnalysis::stoppedError;
            return;
        }

        if (! audioFile.existsAsFile() && file.hasProperty(relativePathKey)) {
            audioFile = baseFolder.getChildFile(file[relativePathKey].toString());
        }

        if (expectedLength <= 0) {
            result.error = damagedError;
            return;
        }

        // The saved length is checked against the file's own before any samples are allocated.
        slicing.readMonoSamples(audioFile, fileResult, shouldStop, expectedLength);

        if (fileResult.error.isNotEmpty()) {
            result.error = fileResult.error;
            return;
        }

        result.files.add(audioFile);
        result.fileSamples.push_back(std::move(fileResult.samples));
    }
}

void CorpusAnalysis::readSlices(const juce::Array<juce::var>& slices, Result& result) const
{
    const auto readNumber = [](const juce::var& value) { return isFinite(value) ? static_cast<double>(value) : std::numeric_limits<double>::quiet_NaN(); };

    for (const juce::var& slice : slices) {
        const juce::Array<juce::var>* mfcc = slice[mfccKey].getArray();

        Slice entry;

        if (mfcc == nullptr || ! isFinite(slice[fileKey])) {
            result.error = damagedError;
            return;
        }

        entry.fileIndex         = static_cast<int>(slice[fileKey]);
        entry.sound.startSample = readSample(slice[startKey]);
        entry.sound.endSample   = readSample(slice[endKey]);
        entry.position          = { static_cast<float>(readNumber(slice[xKey])), static_cast<float>(readNumber(slice[yKey])) };

        if (slice.hasProperty(pitchKey)) {
            entry.sound.pitch = readNumber(slice[pitchKey]);
        }

        if (slice.hasProperty(pitchConfidenceKey)) {
            entry.sound.pitchConfidence = readNumber(slice[pitchConfidenceKey]);
        }

        for (const juce::var& coefficient : *mfcc) {
            entry.sound.meanMfcc.push_back(readNumber(coefficient));
        }

        result.slices.push_back(std::move(entry));
    }

    // Every field read here is checked before buildIndex reads it.
    result.error = sliceError(result);
}
