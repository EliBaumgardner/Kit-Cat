#pragma once

#include "Analysis/CorpusIndex.h"

#include <algorithm>
#include <array>
#include <cstddef>

/*
    The definitions of CorpusIndex's two templates, standardise and search, which are declared and
    described in CorpusIndex.h. They are templates over the size of the caller's fixed arrays and,
    for search, over the distance it is given, so their bodies must be seen where they are called:
    a file that calls either includes this header. TargetMatcher does.
*/

template <size_t Dimensions>
void CorpusIndex::standardise(const std::array<double, Dimensions>& mfccs, int count, std::array<double, Dimensions>& standardised) const noexcept
{
    for (size_t coefficient = 1; coefficient < static_cast<size_t>(count) && coefficient < Dimensions; ++coefficient) {
        standardised[coefficient] = (mfccs[coefficient] - mean[coefficient]) / deviation[coefficient];
    }
}

template <size_t Dimensions, size_t Capacity, typename Distance>
size_t CorpusIndex::search(const std::array<double, Dimensions>& target, size_t wanted, double planeScale, Distance&& distanceTo, std::array<Candidate, Capacity>& found) const noexcept
{
    std::array<int, stackCapacity> stack {};

    size_t stackSize = 0;
    size_t count     = 0;
    size_t worst     = 0;

    wanted = std::min(wanted, Capacity);

    if (nodes.empty() || wanted == 0) {
        return 0;
    }

    stack[stackSize++] = 0;

    while (stackSize > 0) {
        const Node& node = nodes[static_cast<size_t>(stack[--stackSize])];

        const double distance    = distanceTo(node.sliceIndex);
        const double splitOffset = target[static_cast<size_t>(node.splitDim)] - node.splitValue;

        // Keep the slice if the list has room or it beats the worst kept, then find the new worst.
        if (count < wanted || distance < found[worst].distance) {
            if (count < wanted) {
                worst  = count;
                count += 1;
            }

            found[worst] = { distance, node.sliceIndex };
            worst        = 0;

            for (size_t index = 1; index < count; ++index) {
                if (found[index].distance > found[worst].distance) {
                    worst = index;
                }
            }
        }

        // Visit the side of the plane the target is on first, so the far side is pruned more often.
        const int nearChild = splitOffset > 0.0 ? node.rightChild : node.leftChild;
        const int farChild  = splitOffset > 0.0 ? node.leftChild : node.rightChild;

        const bool farMayHoldNearer = count < wanted || splitOffset * splitOffset * planeScale < found[worst].distance;

        if (farChild >= 0 && farMayHoldNearer && stackSize < stackCapacity) {
            stack[stackSize++] = farChild;
        }

        if (nearChild >= 0 && stackSize < stackCapacity) {
            stack[stackSize++] = nearChild;
        }
    }

    return count;
}
