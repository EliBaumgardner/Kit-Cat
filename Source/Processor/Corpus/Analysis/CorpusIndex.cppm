export module KitCat.Analysis:CorpusIndex;

import "Libraries/JuceProcessor.h";
import std;

import :SliceAnalysis;

/*
    CorpusIndex is the index live matching searches for the slices that sound most like the input.
    It holds each slice's mean MFCCs standardised across the corpus (standardisedMfccs), each
    slice's pitch as a MIDI note (pitchNotes), and a KD-tree (nodes) over coefficients 1 and up.
    Coefficient 0 mostly follows loudness, so the tree leaves it out.

    CorpusAnalysis::finish builds the index once. On the audio thread, standardise maps a live
    frame's MFCCs into the same space, and search finds the nearest slices into a CandidateList
    without allocating.

    search takes its distance from the caller and stays exact while that distance is never below
    planeScale times the squared standardised MFCC distance. Under that rule a branch whose
    splitting plane is farther than the worst slice kept cannot hold a nearer one, so search skips
    it. standardise and search are templates, defined in CorpusIndexSearch.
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
