#include "Analysis/CorpusIndex.h"

#include <algorithm>
#include <cmath>
#include <numeric>

void CorpusIndex::build(size_t sliceCount, const SoundAt& soundAt, double minimumFrequency)
{
    size_t coefficients = 0;

    std::vector<size_t> order(sliceCount);

    mean.clear();
    deviation.clear();
    pitchNotes.clear();
    standardisedMfccs.clear();
    nodes.clear();

    if (sliceCount > 0) {
        coefficients = soundAt(0).meanMfcc.size();
    }

    if (coefficients <= 1) {
        return;
    }

    mean             .assign(coefficients, 0.0);
    deviation        .assign(coefficients, 0.0);
    pitchNotes       .assign(sliceCount, 0.0);
    standardisedMfccs.assign(sliceCount * coefficients, 0.0);

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        const SliceAnalysis::Slice& sound = soundAt(slice);

        jassert(sound.meanMfcc.size() == coefficients);

        if (sound.pitch > minimumFrequency) {
            const double frequencyRatio = sound.pitch / SliceAnalysis::referenceFrequency;

            pitchNotes[slice] = SliceAnalysis::referenceNote + SliceAnalysis::semitonesPerOctave * std::log2(frequencyRatio);
        }

        for (size_t coefficient = 0; coefficient < coefficients; ++coefficient) {
            mean[coefficient] += sound.meanMfcc[coefficient];
        }
    }

    for (double& value : mean) {
        value /= static_cast<double>(sliceCount);
    }

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        for (size_t coefficient = 0; coefficient < coefficients; ++coefficient) {
            const double offset = soundAt(slice).meanMfcc[coefficient] - mean[coefficient];

            deviation[coefficient] += offset * offset;
        }
    }

    // A coefficient that barely varies across the corpus is left unscaled rather than blown up.
    for (double& value : deviation) {
        value = std::sqrt(value / static_cast<double>(sliceCount));

        if (value < minimumDeviation) {
            value = 1.0;
        }
    }

    for (size_t slice = 0; slice < sliceCount; ++slice) {
        for (size_t coefficient = 0; coefficient < coefficients; ++coefficient) {
            standardisedMfccs[slice * coefficients + coefficient] = (soundAt(slice).meanMfcc[coefficient] - mean[coefficient]) / deviation[coefficient];
        }
    }

    nodes.reserve(sliceCount);

    std::iota(order.begin(), order.end(), size_t { 0 });

    buildSubTree(order, 0, sliceCount, 0);
}

int CorpusIndex::buildSubTree(std::vector<size_t>& order, size_t start, size_t end, size_t depth)
{
    const size_t coefficients = mean.size();
    const size_t splitDim     = 1 + depth % (coefficients - 1);
    const size_t middle       = start + (end - start) / 2;
    const size_t nodeIndex    = nodes.size();

    if (start >= end) {
        return -1;
    }

    // The median along this depth's coefficient becomes the node; each half becomes a subtree.
    std::nth_element(order.begin() + static_cast<std::ptrdiff_t>(start), order.begin() + static_cast<std::ptrdiff_t>(middle), order.begin() + static_cast<std::ptrdiff_t>(end),
                     [this, coefficients, splitDim](size_t a, size_t b) {
                         return standardisedMfccs[a * coefficients + splitDim] < standardisedMfccs[b * coefficients + splitDim];
                     });

    const size_t sliceIndex = order[middle];

    nodes.push_back({ static_cast<int>(sliceIndex), -1, -1, static_cast<int>(splitDim), standardisedMfccs[sliceIndex * coefficients + splitDim] });

    const int left  = buildSubTree(order, start, middle, depth + 1);
    const int right = buildSubTree(order, middle + 1, end, depth + 1);

    nodes[nodeIndex].leftChild  = left;
    nodes[nodeIndex].rightChild = right;

    return static_cast<int>(nodeIndex);
}

bool CorpusIndex::empty() const noexcept
{
    return nodes.empty();
}

size_t CorpusIndex::coefficientCount() const noexcept
{
    return mean.size();
}

double CorpusIndex::standardised(size_t sliceIndex, size_t coefficient) const noexcept
{
    return standardisedMfccs[sliceIndex * mean.size() + coefficient];
}

double CorpusIndex::pitchNote(size_t sliceIndex) const noexcept
{
    return pitchNotes[sliceIndex];
}

double CorpusIndex::coefficientMean(size_t coefficient) const noexcept
{
    return mean[coefficient];
}

double CorpusIndex::coefficientDeviation(size_t coefficient) const noexcept
{
    return deviation[coefficient];
}
