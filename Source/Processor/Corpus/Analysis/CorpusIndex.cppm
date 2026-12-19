export module KitCat.Analysis:CorpusIndex;

import KitCat.Libraries;
import std;

import :SliceAnalysis;

/*
    The search index over a corpus's slices that live matching walks: each slice's mean MFCCs
    standardised with the corpus's mean and standard deviation (coefficientMean,
    coefficientDeviation, standardisedMfccs, coefficientCount values to a slice), each slice's
    pitch as a MIDI note (pitchNotes, 0 when it has none), and a KD-tree (nodes) over the
    standardised MFCCs that splits on coefficients 1 and up, leaving out coefficient 0, which
    mostly follows loudness. Only build writes them; an index with no nodes is empty.

    build fills it from the slices' sounds, all of which must have the same number of
    coefficients, in three phases (measureMeans, measureDeviations, standardiseSlices) before the
    tree; an index with fewer than two coefficients is empty. A coefficient that barely varies
    across the corpus is left unscaled rather than blown up. Each tree node is the median along
    its depth's coefficient, and each half becomes a subtree.

    standardise maps a live frame's MFCCs into the same space. search finds the wanted nearest
    slices under a distance the caller gives, which must be at least planeScale times the squared
    standardised MFCC distance over coefficients 1 and up: under that rule a branch whose
    splitting plane is farther than the worst slice kept so far cannot hold a nearer one, so the
    search skips it and stays exact. It visits the side of each plane the target is on first, so
    the far side is pruned more often. It keeps its slices in a CandidateList, whose offer keeps a
    slice while the list has room or the slice beats the worst kept. It uses fixed arrays and
    allocates nothing, so it runs on the audio thread. standardise, search and offer are
    templates, defined in the CorpusIndexSearch partition.

    CorpusAnalysis fills one in every Result, and TargetMatcher searches it.
*/

export class CorpusIndex
{
public:
    struct Candidate;

    template <std::size_t Capacity>
    struct CandidateList;

    using SoundAt = std::function<const SliceAnalysis::Slice&(std::size_t sliceIndex)>;

    void build (std::size_t sliceCount, const SoundAt& soundAt, double minimumFrequency);

    template <std::size_t Dimensions>
    void standardise (const std::array<double, Dimensions>& mfccs, int count, std::array<double, Dimensions>& standardised) const noexcept;

    template <std::size_t Dimensions, std::size_t Capacity, typename Distance>
    void search (const std::array<double, Dimensions>& target, double planeScale, const Distance& distanceTo, CandidateList<Capacity>& found) const noexcept;

    struct Candidate
    {
        double distance = 0.0;

        int sliceIndex = -1;
    };

    template <std::size_t Capacity>
    struct CandidateList
    {
        void reset (std::size_t wantedCount) noexcept;
        void offer (double distance, int sliceIndex) noexcept;

        std::array<Candidate, Capacity> entries {};

        std::size_t wanted = 1;
        std::size_t count  = 0;
        std::size_t worst  = 0;
    };

    struct Node
    {
        int sliceIndex = -1;
        int leftChild  = -1;
        int rightChild = -1;
        int splitDim   = 0;

        double splitValue = 0.0;
    };

    std::vector<double> coefficientMean;
    std::vector<double> coefficientDeviation;
    std::vector<double> pitchNotes;
    std::vector<double> standardisedMfccs;
    std::vector<Node>   nodes;

    std::size_t coefficientCount = 0;

    static constexpr int stackCapacity = 64;

private:
    void measureMeans      (std::size_t sliceCount, const SoundAt& soundAt, double minimumFrequency);
    void measureDeviations (std::size_t sliceCount, const SoundAt& soundAt);
    void standardiseSlices (std::size_t sliceCount, const SoundAt& soundAt);

    int buildSubTree (std::vector<std::size_t>& order, std::size_t start, std::size_t end, std::size_t depth);

    static constexpr double minimumDeviation = 1e-6;
};
