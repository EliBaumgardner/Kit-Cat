export module KitCat.Analysis:CorpusIndex;

import "JuceKit/JuceProcessor.h";
import std;

import :SliceAnalysis;

/*
    CorpusIndex finds recorded sounds that resemble the live input. It compares a series of
    numbers describing the shape of each sound's frequency spectrum. The first number mostly
    reflects loudness, so the search skips it. standardise measures the others relative to their
    average and spread across the recordings. This keeps a measurement with a wide range from
    dominating the result just because of its scale.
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
