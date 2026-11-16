#include "Analysis/CorpusAnalysis.h"

#include <flucoma/algorithms/public/Normalization.hpp>
#include <flucoma/algorithms/public/Standardization.hpp>
#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/TensorTypes.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

CorpusAnalysis::Result CorpusAnalysis::analyse(const juce::File& fileOrFolder) const
{
    Result result;

    result.source     = fileOrFolder;
    result.sampleRate = slicing.sampleRate;

    if (! fileOrFolder.exists()) {
        result.error = fileOrFolder.getFileName() + " is no longer at " + fileOrFolder.getParentDirectory().getFullPathName() + ". Load it from where it is now.";
        return result;
    }

    result.files = findAudioFiles(fileOrFolder);

    if (result.files.isEmpty()) {
        result.error = "No audio files in " + fileOrFolder.getFullPathName();
        return result;
    }

    for (int fileIndex = 0; fileIndex < result.files.size(); ++fileIndex) {
        SliceAnalysis::Result fileResult = slicing.analyse(result.files[fileIndex], shouldStop);

        if (fileResult.error.isNotEmpty()) {
            result.error = fileResult.error;
            return result;
        }

        result.fileSamples.push_back(std::move(fileResult.samples));

        for (SliceAnalysis::Slice& sound : fileResult.slices) {
            result.slices.push_back({ fileIndex, std::move(sound), {} });
        }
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

    return result;
}

CorpusAnalysis::Result CorpusAnalysis::load(const juce::File& analysisFile) const
{
    const juce::var json = juce::JSON::parse(analysisFile);

    const juce::Array<juce::var>* files  = json[filesKey].getArray();
    const juce::Array<juce::var>* slices = json[slicesKey].getArray();

    SliceAnalysis reading = slicing;

    Result result;

    if (files == nullptr || slices == nullptr || static_cast<int>(json[versionKey]) != analysisFileVersion) {
        result.error = analysisFile.getFileName() + " is not a Kit-Cat analysis";
        return result;
    }

    reading.sampleRate = json[sampleRateKey];
    result.sampleRate  = reading.sampleRate;
    result.source      = juce::File::createFileWithoutCheckingPath(json[sourceKey].toString());

    if (! result.source.exists() && json.hasProperty(relativeSourceKey)) {
        result.source = analysisFile.getParentDirectory().getChildFile(json[relativeSourceKey].toString());
    }

    for (const juce::var& file : *files) {
        juce::File audioFile = juce::File::createFileWithoutCheckingPath(file[pathKey].toString());

        SliceAnalysis::Result fileResult;

        if (shouldStop()) {
            result.error = SliceAnalysis::stoppedError;
            return result;
        }

        if (! audioFile.existsAsFile() && file.hasProperty(relativePathKey)) {
            audioFile = analysisFile.getParentDirectory().getChildFile(file[relativePathKey].toString());
        }

        reading.readMonoSamples(audioFile, fileResult);

        if (fileResult.error.isNotEmpty()) {
            result.error = fileResult.error;
            return result;
        }

        if (fileResult.lengthInSamples != static_cast<juce::int64>(file[lengthKey])) {
            result.error = audioFile.getFileName() + " has changed since the analysis was saved";
            return result;
        }

        result.files.add(audioFile);
        result.fileSamples.push_back(std::move(fileResult.samples));
    }

    readSlices(*slices, analysisFile.getFileName(), result);

    if (result.error.isNotEmpty()) {
        return result;
    }

    buildIndex(result);

    return result;
}

void CorpusAnalysis::buildIndex(Result& result) const
{
    const size_t sliceCount = result.slices.size();

    size_t coefficientCount = 0;

    std::vector<size_t> order(sliceCount);

    if (sliceCount > 0) {
        coefficientCount = result.slices.front().sound.meanMfcc.size();
    }

    if (coefficientCount <= 1) {
        return;
    }

    result.mfccMean.assign(coefficientCount, 0.0);
    result.mfccStdDev.assign(coefficientCount, 0.0);
    result.pitchNotes.assign(sliceCount, 0.0);
    result.standardizedMfccs.assign(sliceCount * coefficientCount, 0.0);

    result.kdTree.clear();
    result.kdTree.reserve(sliceCount);

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        const SliceAnalysis::Slice& sound = result.slices[slice].sound;

        if (sound.pitch > slicing.minimumFrequency) {
            const double frequencyRatio = sound.pitch / SliceAnalysis::referenceFrequency;

            result.pitchNotes[slice] = SliceAnalysis::referenceNote + SliceAnalysis::semitonesPerOctave * std::log2(frequencyRatio);
        }

        for (size_t coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            result.mfccMean[coefficient] += sound.meanMfcc[coefficient];
        }
    }

    for (double& mean : result.mfccMean) {
        mean /= static_cast<double>(sliceCount);
    }

    for (const Slice& slice : result.slices) {
        for (size_t coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            const double deviation = slice.sound.meanMfcc[coefficient] - result.mfccMean[coefficient];

            result.mfccStdDev[coefficient] += deviation * deviation;
        }
    }

    for (double& deviation : result.mfccStdDev) {
        deviation = std::sqrt(deviation / static_cast<double>(sliceCount));

        if (deviation < minimumDeviation) {
            deviation = 1.0;
        }
    }

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        for (size_t coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            const double value = result.slices[slice].sound.meanMfcc[coefficient];

            result.standardizedMfccs[slice * coefficientCount + coefficient] = (value - result.mfccMean[coefficient]) / result.mfccStdDev[coefficient];
        }
    }

    std::iota(order.begin(), order.end(), size_t { 0 });

    buildSubTree(result, order, 0, sliceCount, 0);
}

juce::Array<juce::File> CorpusAnalysis::findAudioFiles(const juce::File& fileOrFolder)
{
    juce::Array<juce::File> files;

    if (fileOrFolder.existsAsFile()) {
        files.add(fileOrFolder);
        return files;
    }

    files = fileOrFolder.findChildFiles(juce::File::findFiles, true, audioFilePattern);

    files.sort();

    return files;
}

juce::String CorpusAnalysis::describe(const Result& result)
{
    if (result.error.isNotEmpty()) {
        return result.error;
    }

    return juce::String(static_cast<int>(result.slices.size())) + " slices from " + juce::String(result.files.size()) + " files at " + juce::String(result.sampleRate) + " Hz";
}

juce::String CorpusAnalysis::summarise(const Result& result)
{
    juce::String text = describe(result) + "\n";

    if (result.error.isNotEmpty()) {
        return text;
    }

    for (const Slice& slice : result.slices) {
        const double startSeconds = static_cast<double>(slice.sound.startSample) / result.sampleRate;

        text << "  " << result.files[slice.fileIndex].getFileName() << " " << juce::String(startSeconds, 3) << " s  map " << juce::String(slice.position.x, 3) << " " << juce::String(slice.position.y, 3) << "\n";
    }

    return text;
}

juce::String CorpusAnalysis::save(const Result& result, const juce::File& analysisFile)
{
    juce::DynamicObject::Ptr json = new juce::DynamicObject();

    juce::Array<juce::var> files;
    juce::Array<juce::var> slices;

    for (int fileIndex = 0; fileIndex < result.files.size(); ++fileIndex) {
        juce::DynamicObject::Ptr file = new juce::DynamicObject();

        const juce::int64 length = static_cast<juce::int64>(result.fileSamples[static_cast<size_t>(fileIndex)].size());

        file->setProperty(pathKey, result.files[fileIndex].getFullPathName());
        file->setProperty(relativePathKey, result.files[fileIndex].getRelativePathFrom(analysisFile.getParentDirectory()));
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
    json->setProperty(relativeSourceKey, result.source.getRelativePathFrom(analysisFile.getParentDirectory()));
    json->setProperty(filesKey, files);
    json->setProperty(slicesKey, slices);

    if (! analysisFile.replaceWithText(juce::JSON::toString(juce::var(json.get()), false, std::numeric_limits<double>::max_digits10))) {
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

void CorpusAnalysis::readSlices(const juce::Array<juce::var>& slices, const juce::String& analysisFileName, Result& result) const
{
    const juce::String damaged = analysisFileName + " is damaged";

    for (const juce::var& slice : slices) {
        const juce::Array<juce::var>* mfcc = slice[mfccKey].getArray();

        Slice entry;

        entry.fileIndex         = slice[fileKey];
        entry.sound.startSample = slice[startKey];
        entry.sound.endSample   = slice[endKey];
        entry.position          = { static_cast<float>(slice[xKey]), static_cast<float>(slice[yKey]) };

        if (slice.hasProperty(pitchKey)) {
            entry.sound.pitch = slice[pitchKey];
        }

        if (slice.hasProperty(pitchConfidenceKey)) {
            entry.sound.pitchConfidence = slice[pitchConfidenceKey];
        }

        if (entry.fileIndex < 0 || entry.fileIndex >= result.files.size() || mfcc == nullptr || entry.sound.startSample < 0 || entry.sound.startSample >= entry.sound.endSample
            || entry.sound.endSample > static_cast<juce::int64>(result.fileSamples[static_cast<size_t>(entry.fileIndex)].size())) {
            result.error = damaged;
            return;
        }

        for (const juce::var& coefficient : *mfcc) {
            entry.sound.meanMfcc.push_back(coefficient);
        }

        if (! result.slices.empty() && entry.sound.meanMfcc.size() != result.slices.front().sound.meanMfcc.size()) {
            result.error = damaged;
            return;
        }

        result.slices.push_back(std::move(entry));
    }
}

int CorpusAnalysis::buildSubTree(Result& result, std::vector<size_t>& order, size_t start, size_t end, size_t depth) const
{
    const size_t coefficientCount = result.mfccMean.size();
    const size_t splitDim         = 1 + depth % (coefficientCount - 1);
    const size_t middle           = start + (end - start) / 2;
    const size_t nodeIndex        = result.kdTree.size();

    const std::vector<size_t>::iterator firstElement  = order.begin() + start;
    const std::vector<size_t>::iterator middleElement = order.begin() + middle;
    const std::vector<size_t>::iterator lastElement   = order.begin() + end;

    if (start >= end) {
        return -1;
    }

    std::nth_element(firstElement, middleElement, lastElement,[&](size_t a, size_t b) {
        return result.standardizedMfccs[a * coefficientCount + splitDim] < result.standardizedMfccs[b * coefficientCount + splitDim];
    });

    const size_t sliceIndex = order[middle];

    const double splitValue = result.standardizedMfccs[sliceIndex * coefficientCount + splitDim];

    result.kdTree.push_back({ static_cast<int>(sliceIndex), -1, -1, static_cast<int>(splitDim), splitValue });

    const int left  = buildSubTree(result, order, start, middle, depth + 1);
    const int right = buildSubTree(result, order, middle + 1, end, depth + 1);

    result.kdTree[nodeIndex].leftChild  = left;
    result.kdTree[nodeIndex].rightChild = right;

    return static_cast<int>(nodeIndex);
}
