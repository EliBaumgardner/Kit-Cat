#include "Processor/Corpus/Analysis/CorpusIndex.h"

#include <algorithm>
#include <cmath>
#include <numeric>

void CorpusIndex::build(size_t sliceCount, const SoundAt& soundAt, double minimumFrequency)
{
    std::vector<size_t> order(sliceCount);

    coefficientMean.clear();
    coefficientDeviation.clear();
    pitchNotes.clear();
    standardisedMfccs.clear();
    nodes.clear();

    coefficientCount = 0;

    if (sliceCount > 0) {
        coefficientCount = soundAt(0).meanMfcc.size();
    }

    if (coefficientCount <= 1) {
        coefficientCount = 0;
        return;
    }

    measureMeans(sliceCount, soundAt, minimumFrequency);
    measureDeviations(sliceCount, soundAt);
    standardiseSlices(sliceCount, soundAt);

    nodes.reserve(sliceCount);

    std::iota(order.begin(), order.end(), size_t { 0 });

    buildSubTree(order, 0, sliceCount, 0);
}

void CorpusIndex::measureMeans(size_t sliceCount, const SoundAt& soundAt, double minimumFrequency)
{
    coefficientMean.assign(coefficientCount, 0.0);
    pitchNotes.assign(sliceCount, 0.0);

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        const SliceAnalysis::Slice& sound = soundAt(slice);

        jassert(sound.meanMfcc.size() == coefficientCount);

        if (sound.pitch > minimumFrequency) {
            const double frequencyRatio = sound.pitch / SliceAnalysis::referenceFrequency;

            pitchNotes[slice] = SliceAnalysis::referenceNote + SliceAnalysis::semitonesPerOctave * std::log2(frequencyRatio);
        }

        for (size_t coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            coefficientMean[coefficient] += sound.meanMfcc[coefficient];
        }
    }

    for (double& value : coefficientMean) {
        value /= static_cast<double>(sliceCount);
    }
}

void CorpusIndex::measureDeviations(size_t sliceCount, const SoundAt& soundAt)
{
    coefficientDeviation.assign(coefficientCount, 0.0);

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        for (size_t coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            const double offset = soundAt(slice).meanMfcc[coefficient] - coefficientMean[coefficient];

            coefficientDeviation[coefficient] += offset * offset;
        }
    }

    for (double& value : coefficientDeviation) {
        value = std::sqrt(value / static_cast<double>(sliceCount));

        if (value < minimumDeviation) {
            value = 1.0;
        }
    }
}

void CorpusIndex::standardiseSlices(size_t sliceCount, const SoundAt& soundAt)
{
    standardisedMfccs.assign(sliceCount * coefficientCount, 0.0);

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        const std::vector<double>& mfccs = soundAt(slice).meanMfcc;

        for (size_t coefficient = 0; coefficient < coefficientCount; ++coefficient) {
            const double offset = mfccs[coefficient] - coefficientMean[coefficient];

            standardisedMfccs[slice * coefficientCount + coefficient] = offset / coefficientDeviation[coefficient];
        }
    }
}

int CorpusIndex::buildSubTree(std::vector<size_t>& order, size_t start, size_t end, size_t depth)
{
    const size_t splitDim  = 1 + depth % (coefficientCount - 1);
    const size_t middle    = start + (end - start) / 2;
    const size_t nodeIndex = nodes.size();

    const auto first  = order.begin() + static_cast<std::ptrdiff_t>(start);
    const auto median = order.begin() + static_cast<std::ptrdiff_t>(middle);
    const auto last   = order.begin() + static_cast<std::ptrdiff_t>(end);

    const auto alongSplit = [this, splitDim](size_t a, size_t b) {
        return standardisedMfccs[a * coefficientCount + splitDim] < standardisedMfccs[b * coefficientCount + splitDim];
    };

    if (start >= end) {
        return -1;
    }

    std::nth_element(first, median, last, alongSplit);

    const size_t sliceIndex = order[middle];
    const double splitValue = standardisedMfccs[sliceIndex * coefficientCount + splitDim];

    nodes.push_back({ static_cast<int>(sliceIndex), -1, -1, static_cast<int>(splitDim), splitValue });

    const int left  = buildSubTree(order, start, middle, depth + 1);
    const int right = buildSubTree(order, middle + 1, end, depth + 1);

    nodes[nodeIndex].leftChild  = left;
    nodes[nodeIndex].rightChild = right;

    return static_cast<int>(nodeIndex);
}
