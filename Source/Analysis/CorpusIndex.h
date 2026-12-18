#pragma once

#include "Analysis/SliceAnalysis.h"

#include <array>
#include <cstddef>
#include <functional>
#include <vector>

/*
    The search index over a corpus's slices that live matching walks: each slice's mean MFCCs
    standardised with the corpus's mean and standard deviation, each slice's pitch as a MIDI note
    (0 when it has none), and a KD-tree over the standardised MFCCs that splits on coefficients 1
    and up, leaving out coefficient 0, which mostly follows loudness.

    build fills it from the slices' sounds, all of which must have the same number of
    coefficients; an index with fewer than two coefficients is empty. standardise maps a live
    frame's MFCCs into the same space. search finds the wanted nearest slices under a distance the
    caller gives, which must be at least planeScale times the squared standardised MFCC distance
    over coefficients 1 and up: under that rule a branch whose splitting plane is farther than the
    worst slice kept so far cannot hold a nearer one, so the search skips it and stays exact. It
    uses fixed arrays and allocates nothing, so it runs on the audio thread. standardise and
    search are templates, defined in CorpusIndexSearch.h.

    CorpusAnalysis::buildIndex fills one in every Result, and TargetMatcher searches it.
*/

class CorpusIndex
{
public:
    struct Candidate
    {
        double distance = 0.0;

        int sliceIndex = -1;
    };

    struct Node
    {
        int sliceIndex = -1;
        int leftChild  = -1;
        int rightChild = -1;
        int splitDim   = 0;

        double splitValue = 0.0;
    };

    using SoundAt = std::function<const SliceAnalysis::Slice&(size_t sliceIndex)>;

    void build (size_t sliceCount, const SoundAt& soundAt, double minimumFrequency);

    // Defined in CorpusIndexSearch.h, which a caller of either includes.
    template <size_t Dimensions>
    void standardise (const std::array<double, Dimensions>& mfccs, int count, std::array<double, Dimensions>& standardised) const noexcept;

    template <size_t Dimensions, size_t Capacity, typename Distance>
    size_t search (const std::array<double, Dimensions>& target, size_t wanted, double planeScale, Distance&& distanceTo, std::array<Candidate, Capacity>& found) const noexcept;

    [[nodiscard]] bool   empty                () const noexcept;
    [[nodiscard]] size_t coefficientCount     () const noexcept;
    [[nodiscard]] double standardised         (size_t sliceIndex, size_t coefficient) const noexcept;
    [[nodiscard]] double pitchNote            (size_t sliceIndex) const noexcept;
    [[nodiscard]] double coefficientMean      (size_t coefficient) const noexcept;
    [[nodiscard]] double coefficientDeviation (size_t coefficient) const noexcept;

    static constexpr int stackCapacity = 64;

private:
    int buildSubTree (std::vector<size_t>& order, size_t start, size_t end, size_t depth);

    std::vector<double> mean;
    std::vector<double> deviation;
    std::vector<double> pitchNotes;
    std::vector<double> standardisedMfccs;
    std::vector<Node>   nodes;

    static constexpr double minimumDeviation = 1e-6;
};
