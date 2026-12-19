module;

#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/TensorTypes.hpp>
#include <Eigen/Core>
#include <Eigen/SparseCore>

export module KitCat.Analysis:MapLayout;

import KitCat.Libraries;
import std;

/*
    MapLayout places points on a 2D map so that points with similar descriptors land near each
    other. CorpusAnalysis calls train with each slice's standardised MFCCs and scales the returned
    positions to 0 to 1.

    The method is UMAP, and train is a port of FluCoMa's UMAP::train made so that a layout can stop
    part-way. FluCoMa's version runs to the end once started, and the layout takes most of an
    analysis's time. train asks shouldStop for every point of the neighbour graph and on every
    round, and returns an empty matrix when it answers true.

    neighbourCount, minimumDistance, iterationCount, learningRate and seed are UMAP's settings, and
    settingsError names the first one outside its range. train runs UMAP's phases in FluCoMa's
    order, so the random choices come in the same sequence and MapLayoutTests can check it against
    UMAP::train with the same seed. MapLayout never includes FluCoMa's UMAP.hpp or
    DistanceFuncs.hpp: DistanceFuncs.hpp defines a function that is not inline, and MapLayoutTests
    already includes it.
*/

export class MapLayout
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
