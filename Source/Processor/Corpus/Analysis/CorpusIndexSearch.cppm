export module KitCat.Analysis:CorpusIndexSearch;

import "JuceKit/JuceProcessor.h";
import std;

import :CorpusIndex;
import :SliceAnalysis;

/*
    CorpusIndex::search finds the nearest sounds without checking every recorded slice. It can
    skip a group only when even its closest possible match would lose to a result already found.
    The caller supplies planeScale, the smallest weight the distance calculation gives to
    differences in tone. Setting it too high could hide a better match. TargetMatcher::match shows
    how the pitch setting changes that weight.
*/

template <std::size_t Dimensions>
void CorpusIndex::standardise(const std::array<double, Dimensions>& mfccs, int count, std::array<double, Dimensions>& standardised) const noexcept
{
    for (std::size_t coefficient = 1; coefficient < static_cast<std::size_t>(count) && coefficient < Dimensions; ++coefficient) {
        standardised[coefficient] = (mfccs[coefficient] - coefficientMean[coefficient]) / coefficientDeviation[coefficient];
    }
}

template <std::size_t Dimensions, std::size_t Capacity, typename Distance>
void CorpusIndex::search(const std::array<double, Dimensions>& target, double planeScale, const Distance& distanceTo, CandidateList<Capacity>& found) const noexcept
{
    std::array<int, stackCapacity> stack {};

    std::size_t stackSize = 1;

    found.reset(found.wanted);

    if (nodes.empty() || found.wanted == 0) {
        return;
    }

    while (stackSize > 0) {
        const Node& node = nodes[static_cast<std::size_t>(stack[--stackSize])];

        const double splitOffset = target[static_cast<std::size_t>(node.splitDim)] - node.splitValue;

        int nearChild = node.leftChild;
        int farChild  = node.rightChild;

        found.offer(distanceTo(node.sliceIndex), node.sliceIndex);

        if (splitOffset > 0.0) {
            std::swap(nearChild, farChild);
        }

        const bool farMayHoldNearer = found.count < found.wanted || splitOffset * splitOffset * planeScale < found.entries[found.worst].distance;

        if (farChild >= 0 && farMayHoldNearer && stackSize < stackCapacity) {
            stack[stackSize++] = farChild;
        }

        if (nearChild >= 0 && stackSize < stackCapacity) {
            stack[stackSize++] = nearChild;
        }
    }
}

template <std::size_t Capacity>
void CorpusIndex::CandidateList<Capacity>::reset(std::size_t wantedCount) noexcept
{
    wanted = std::min(wantedCount, Capacity);
    count  = 0;
    worst  = 0;
}

template <std::size_t Capacity>
void CorpusIndex::CandidateList<Capacity>::offer(double distance, int sliceIndex) noexcept
{
    if (count >= wanted && distance >= entries[worst].distance) {
        return;
    }

    if (count < wanted) {
        worst  = count;
        count += 1;
    }

    entries[worst] = { distance, sliceIndex };
    worst          = 0;

    for (std::size_t index = 1; index < count; ++index) {
        if (entries[index].distance > entries[worst].distance) {
            worst = index;
        }
    }
}
