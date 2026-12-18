#pragma once

#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/TensorTypes.hpp>

#include <juce_core/juce_core.h>

#include <Eigen/Core>
#include <Eigen/SparseCore>

#include <functional>
#include <optional>
#include <random>
#include <string>

/*
    The settings and steps that place points on a 2D map so that points with similar descriptors
    land near each other. train takes one row of descriptors per point and returns one row of two
    coordinates per point, in no fixed range; CorpusAnalysis scales them to 0 to 1.

    The method is UMAP, ported from FluCoMa's UMAP::train so that it can stop part-way. It links
    each point to its neighbourCount nearest points, weighting each link by how near they are,
    makes a starting layout from those links, and then over iterationCount rounds pulls linked
    points together and pushes randomly chosen points apart, in steps that shrink from
    learningRate toward zero. minimumDistance sets how tightly close points may pack. seed fixes
    the random choices; when it is empty, each run differs. settingsError names the first setting
    outside its range (fewer than minimumNeighbourCount neighbours leaves findSigma nothing to
    read); CorpusAnalysis refuses to run with one.

    train runs UMAP's phases in FluCoMa's order, so the random choices are drawn in the same
    sequence. buildGraph links each point to its nearest neighbours (linkNeighbours, leaving out
    the first hit, which is the point itself; a point is its own nearest neighbour, so at most
    size - 1 others can be linked to it), weights each link by exp(-(d - nearest) / sigma), so
    every point's nearest link weighs 1, and symmetrises the graph as a fuzzy union,
    w + w' - w * w'. findSigma runs, for each point, searchSigma's binary search for the bandwidth
    at which its neighbours' summed membership, measured from its nearest neighbour, equals
    log2(neighbours), as UMAP's smooth_knn_dist does. fitCurve fits a and b of the curve
    1 / (1 + a d^2b) to the target attraction for minimumDistance. normalizeEmbedding scales the
    spectral layout so its largest coordinate is 10, adds a little noise to separate equal points,
    and stretches each axis to 0 to 10, as FluCoMa does before the first epoch. sampleEdges turns
    each edge of the graph into a (head, tail) pair, sampled in proportion to its weight.
    optimizeLayout is stochastic gradient descent over the edges: moveEdge pulls each due edge's
    two points together, then pushAway pushes the head away from a few random points. Gradients
    are clipped to gradientBound, and the step size (Descent's alpha) falls linearly from
    learningRate to 0 over the epochs.

    CorpusAnalysis holds one as layout and runs it on CorpusLoader's worker thread. train asks
    shouldStop for every point while linking and on every round, and returns an empty matrix when
    it answers true. MapLayoutTests checks it against FluCoMa's UMAP::train with the same seed.
*/

class MapLayout
{
public:
    using DataSet = fluid::FluidDataSet<std::string, double, 1>;

    [[nodiscard]] fluid::RealMatrix train (const DataSet& descriptors, const std::function<bool()>& shouldStop) const;

    [[nodiscard]] juce::String settingsError () const;

    int neighbourCount = 15;
    int iterationCount = 200;

    double minimumDistance = 0.1;
    double learningRate    = 1.0;

    std::optional<unsigned int> seed;

    static constexpr int minimumNeighbourCount = 2;
    static constexpr int maximumNeighbourCount = 200;
    static constexpr int maximumIterationCount = 10000;

    static constexpr double maximumMinimumDistance = 100.0;

private:
    struct Edges;
    struct Curve;
    struct Descent;

    using MapPoint = Eigen::Array<double, 1, 2>;

    Eigen::SparseMatrix<double> buildGraph     (const DataSet& descriptors, fluid::index neighbours, const std::function<bool()>& shouldStop) const;
    Eigen::SparseMatrix<double> linkNeighbours (const DataSet& descriptors, Eigen::ArrayXXd& distances, const std::function<bool()>& shouldStop) const;

    Eigen::ArrayXd  findSigma          (const Eigen::ArrayXXd& distances, fluid::index neighbours) const;
    Eigen::ArrayXXd normalizeEmbedding (const Eigen::ArrayXXd& embedding, std::mt19937_64& random) const;

    [[nodiscard]] double searchSigma (const Eigen::ArrayXXd& distances, fluid::index point, double target) const;
    [[nodiscard]] Curve  fitCurve    () const;
    [[nodiscard]] Edges  sampleEdges (Eigen::SparseMatrix<double>& graph) const;

    void optimizeLayout (Descent& descent, const std::function<bool()>& shouldStop) const;
    void moveEdge       (Descent& descent, fluid::index edge, fluid::index epoch) const;
    void pushAway       (Descent& descent, int head, fluid::index negativeCount, MapPoint& current) const;

    struct Edges
    {
        Eigen::ArrayXi heads;
        Eigen::ArrayXi tails;

        Eigen::ArrayXd epochsPerSample;
    };

    struct Curve
    {
        double a = 1.0;
        double b = 1.0;
    };

    struct Descent
    {
        Eigen::ArrayXXd& embedding;
        const Edges&     edges;
        Curve            curve;
        std::mt19937_64& random;

        std::uniform_int_distribution<fluid::index> randomPoint;

        Eigen::ArrayXd epochsPerNegativeSample;
        Eigen::ArrayXd nextEpoch;
        Eigen::ArrayXd nextNegativeEpoch;

        double alpha = 0.0;
    };

    struct AbCurve
    {
        explicit AbCurve (double minimumDistance);

        int operator() (const Eigen::VectorXd& ab, Eigen::VectorXd& residuals) const;
        int values     () const;
        int inputs     () const;

        using Scalar       = double;
        using InputType    = Eigen::VectorXd;
        using ValueType    = Eigen::VectorXd;
        using JacobianType = Eigen::MatrixXd;

        enum
        {
            InputsAtCompileTime = 2,
            ValuesAtCompileTime = 300
        };

        Eigen::ArrayXd distances;
        Eigen::ArrayXd targets;
    };

    static constexpr fluid::index dimensionCount = 2;

    static constexpr int sigmaIterationCount = 64;

    static constexpr double sigmaTolerance     = 1e-5;
    static constexpr double negativeSampleRate = 5.0;
    static constexpr double gradientBound      = 4.0;
    static constexpr double repulsionFloor     = 0.001;
    static constexpr double embeddingExtent    = 10.0;
    static constexpr double separationNoise    = 1e-4;
};
