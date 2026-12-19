module;

#include <flucoma/algorithms/public/Normalization.hpp>
#include <flucoma/algorithms/public/Standardization.hpp>
#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/TensorTypes.hpp>

module KitCat.Analysis;

import KitCat.Libraries;
import std;

CorpusAnalysis::Result CorpusAnalysis::analyse(const juce::File& fileOrFolder) const
{
    const juce::String folderName = fileOrFolder.getParentDirectory().getFullPathName();

    Result result;

    result.source = fileOrFolder;
    result.error  = settingsError();

    if (result.error.isNotEmpty()) {
        return result;
    }

    if (! fileOrFolder.exists()) {
        result.error = fileOrFolder.getFileName() + " is no longer at " + folderName + ". Load it from where it is now.";
        return result;
    }

    const juce::Array<juce::File> found = findAudioFiles(fileOrFolder);

    sliceFiles(found, result);

    if (result.error.isEmpty()) {
        result.error = countError(result, fileOrFolder, ! found.isEmpty());
    }

    if (result.error.isEmpty()) {
        layOutMap(result);
    }

    if (result.error.isEmpty()) {
        finish(result);
    }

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

    result.error = headerError(json);

    if (result.error.isNotEmpty()) {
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

    if (result.error.isEmpty()) {
        finish(result);
    }

    return result;
}

void CorpusAnalysis::finish(Result& result) const
{
    const CorpusIndex::SoundAt soundAt = [&result](std::size_t slice) -> const SliceAnalysis::Slice& { return result.slices[slice].sound; };

    result.index.build(result.slices.size(), soundAt, slicing.minimumFrequency);

    result.error = validate(result);
}

juce::Array<juce::File> CorpusAnalysis::findAudioFiles(const juce::File& fileOrFolder) const
{
    juce::Array<juce::File> files;

    if (fileOrFolder.existsAsFile()) {
        files.add(fileOrFolder);
        return files;
    }

    const juce::RangedDirectoryIterator entries(fileOrFolder, true, audioFilePattern, juce::File::findFiles, juce::File::FollowSymlinks::noCycles);

    for (const juce::DirectoryEntry& entry : entries) {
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

    if (result.index.nodes.empty() || result.index.coefficientCount != result.slices.front().sound.meanMfcc.size()) {
        return damagedError;
    }

    return {};
}

juce::var CorpusAnalysis::toJson(const Result& result, const juce::File& baseFolder)
{
    juce::DynamicObject::Ptr json = new juce::DynamicObject();

    json->setProperty(versionKey, analysisFileVersion);
    json->setProperty(sampleRateKey, result.sampleRate);
    json->setProperty(sourceKey, result.source.getFullPathName());
    json->setProperty(relativeSourceKey, result.source.getRelativePathFrom(baseFolder));
    json->setProperty(filesKey, filesToJson(result, baseFolder));
    json->setProperty(slicesKey, slicesToJson(result));

    return json.get();
}

juce::String CorpusAnalysis::save(const Result& result, const juce::File& analysisFile)
{
    const juce::var json = toJson(result, analysisFile.getParentDirectory());

    const juce::String text = juce::JSON::toString(json, false, std::numeric_limits<double>::max_digits10);

    if (! analysisFile.replaceWithText(text)) {
        return "Could not write " + analysisFile.getFullPathName();
    }

    return {};
}

void CorpusAnalysis::sliceFiles(const juce::Array<juce::File>& found, Result& result) const
{
    for (const juce::File& file : found) {
        SliceAnalysis::Result fileResult = slicing.analyse(file, shouldStop);

        const int fileIndex = result.files.size();

        if (shouldStop()) {
            break;
        }

        if (fileResult.error.isNotEmpty()) {
            result.skippedFiles.add(file);
            continue;
        }

        result.files.add(file);
        result.fileSamples.push_back(std::move(fileResult.samples));

        for (SliceAnalysis::Slice& sound : fileResult.slices) {
            result.slices.push_back({ fileIndex, std::move(sound), {} });
        }
    }

    if (shouldStop()) {
        result.error = SliceAnalysis::stoppedError;
    }
}

void CorpusAnalysis::layOutMap(Result& result) const
{
    const fluid::index sliceCount = static_cast<fluid::index>(result.slices.size());

    fluid::FluidTensor<std::string, 1> ids(sliceCount);

    fluid::RealMatrix embedding;
    fluid::RealMatrix positions(sliceCount, 2);

    fluid::algorithm::Normalization normalization;

    for (fluid::index slice = 0; slice < sliceCount; ++slice) {
        ids(slice) = std::to_string(slice);
    }

    const MapLayout::DataSet scaledSet(ids, standardisedDescriptors(result));

    embedding = layout.train(scaledSet, shouldStop);

    if (shouldStop()) {
        result.error = SliceAnalysis::stoppedError;
        return;
    }

    normalization.init(0.0, 1.0, embedding);
    normalization.process(embedding, positions);

    for (fluid::index slice = 0; slice < sliceCount; ++slice) {
        const juce::Point<double> position { positions(slice, 0), positions(slice, 1) };

        result.slices[static_cast<std::size_t>(slice)].position = position.toFloat();
    }
}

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

double readNumber(const juce::var& value)
{
    if (! isFinite(value)) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    return static_cast<double>(value);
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
    for (const juce::var& slice : slices) {
        const juce::Array<juce::var>* mfcc = slice[mfccKey].getArray();

        if (mfcc == nullptr || ! isFinite(slice[fileKey])) {
            result.error = damagedError;
            return;
        }

        result.slices.push_back(readSlice(slice, *mfcc));
    }

    result.error = sliceError(result);
}

fluid::RealMatrix CorpusAnalysis::standardisedDescriptors(const Result& result) const
{
    const fluid::index sliceCount       = static_cast<fluid::index>(result.slices.size());
    const fluid::index coefficientCount = slicing.coefficientCount;

    fluid::RealMatrix descriptors(sliceCount, coefficientCount);
    fluid::RealMatrix scaled(sliceCount, coefficientCount);

    fluid::algorithm::Standardization standardization;

    for (fluid::index slice = 0; slice < sliceCount; ++slice) {
        const std::vector<double>& meanMfcc = result.slices[static_cast<std::size_t>(slice)].sound.meanMfcc;

        for (fluid::index coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            descriptors(slice, coefficient) = meanMfcc[static_cast<std::size_t>(coefficient)];
        }
    }

    standardization.init(descriptors);
    standardization.process(descriptors, scaled);

    return scaled;
}

CorpusAnalysis::Slice CorpusAnalysis::readSlice(const juce::var& slice, const juce::Array<juce::var>& mfcc)
{
    Slice entry;

    entry.fileIndex         = static_cast<int>(slice[fileKey]);
    entry.sound.startSample = readSample(slice[startKey]);
    entry.sound.endSample   = readSample(slice[endKey]);
    entry.position          = juce::Point<double>(readNumber(slice[xKey]), readNumber(slice[yKey])).toFloat();

    if (slice.hasProperty(pitchKey)) {
        entry.sound.pitch = readNumber(slice[pitchKey]);
    }

    if (slice.hasProperty(pitchConfidenceKey)) {
        entry.sound.pitchConfidence = readNumber(slice[pitchConfidenceKey]);
    }

    for (const juce::var& coefficient : mfcc) {
        entry.sound.meanMfcc.push_back(readNumber(coefficient));
    }

    return entry;
}

juce::String CorpusAnalysis::countError(const Result& result, const juce::File& fileOrFolder, bool foundAny)
{
    const int sliceCount = static_cast<int>(result.slices.size());

    if (result.files.isEmpty() && foundAny) {
        return "No readable audio files in " + fileOrFolder.getFullPathName();
    }

    if (result.files.isEmpty()) {
        return "No audio files in " + fileOrFolder.getFullPathName();
    }

    if (sliceCount < minimumSliceCount) {
        return "Only " + juce::String(sliceCount) + " slices; the map needs at least " + juce::String(minimumSliceCount);
    }

    return {};
}

juce::String CorpusAnalysis::headerError(const juce::var& json)
{
    const juce::var version = json[versionKey];
    const juce::var rate    = json[sampleRateKey];

    const bool hasLists = json[filesKey].getArray() != nullptr && json[slicesKey].getArray() != nullptr;

    if (! hasLists || ! isFinite(version) || static_cast<int>(version) != analysisFileVersion) {
        return "This is not a Kit-Cat analysis";
    }

    if (! isFinite(rate) || static_cast<double>(rate) != SliceAnalysis::sampleRate) {
        return "The analysis was made at a sample rate Kit-Cat does not use";
    }

    return {};
}

juce::String CorpusAnalysis::sliceError(const Result& result)
{
    const std::size_t fileCount  = static_cast<std::size_t>(result.files.size());
    const int         sliceCount = static_cast<int>(result.slices.size());

    const juce::String fewest = juce::String(SliceAnalysis::minimumCoefficientCount);
    const juce::String most   = juce::String(SliceAnalysis::maximumCoefficientCount);

    if (result.sampleRate != SliceAnalysis::sampleRate || result.fileSamples.size() != fileCount) {
        return damagedError;
    }

    if (sliceCount < minimumSliceCount) {
        return "Only " + juce::String(sliceCount) + " slices; the map needs at least " + juce::String(minimumSliceCount);
    }

    const std::size_t coefficients = result.slices.front().sound.meanMfcc.size();

    if (coefficients < static_cast<std::size_t>(SliceAnalysis::minimumCoefficientCount) || coefficients > static_cast<std::size_t>(SliceAnalysis::maximumCoefficientCount)) {
        return "The analysis must have between " + fewest + " and " + most + " MFCCs";
    }

    for (const Slice& slice : result.slices) {
        if (isDamaged(slice, result, coefficients)) {
            return damagedError;
        }
    }

    return {};
}

juce::Array<juce::var> CorpusAnalysis::filesToJson(const Result& result, const juce::File& baseFolder)
{
    juce::Array<juce::var> files;

    for (int fileIndex = 0; fileIndex < result.files.size(); ++fileIndex) {
        juce::DynamicObject::Ptr file = new juce::DynamicObject();

        const juce::int64 length = static_cast<juce::int64>(result.fileSamples[static_cast<std::size_t>(fileIndex)].size());

        file->setProperty(pathKey, result.files[fileIndex].getFullPathName());
        file->setProperty(relativePathKey, result.files[fileIndex].getRelativePathFrom(baseFolder));
        file->setProperty(lengthKey, length);

        files.add(file.get());
    }

    return files;
}

juce::Array<juce::var> CorpusAnalysis::slicesToJson(const Result& result)
{
    juce::Array<juce::var> slices;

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

    return slices;
}

bool CorpusAnalysis::isDamaged(const Slice& slice, const Result& result, std::size_t coefficients)
{
    const auto finite = [](double value) { return std::isfinite(value); };

    const SliceAnalysis::Slice& sound = slice.sound;

    const bool inFile = slice.fileIndex >= 0 && static_cast<std::size_t>(slice.fileIndex) < result.fileSamples.size();
    const bool onMap  = slice.position.x >= 0.0f && slice.position.x <= 1.0f && slice.position.y >= 0.0f && slice.position.y <= 1.0f;

    if (! inFile || sound.meanMfcc.size() != coefficients || ! onMap) {
        return true;
    }

    const juce::int64 fileLength = static_cast<juce::int64>(result.fileSamples[static_cast<std::size_t>(slice.fileIndex)].size());

    if (sound.startSample < 0 || sound.startSample >= sound.endSample || sound.endSample > fileLength) {
        return true;
    }

    return ! std::all_of(sound.meanMfcc.begin(), sound.meanMfcc.end(), finite) || ! finite(sound.pitch) || ! finite(sound.pitchConfidence);
}
