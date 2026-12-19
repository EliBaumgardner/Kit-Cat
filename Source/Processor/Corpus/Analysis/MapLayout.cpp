module;

#include "Libraries/JuceMacros.h"
#include <Eigen/Core>
#include <Eigen/SparseCore>
#include <flucoma/algorithms/public/KDTree.hpp>
#include <flucoma/algorithms/util/AlgorithmUtils.hpp>
#include <flucoma/algorithms/util/SpectralEmbedding.hpp>
#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/TensorTypes.hpp>
#include <unsupported/Eigen/NonLinearOptimization>
#include <unsupported/Eigen/NumericalDiff>

module KitCat.Analysis;

import KitCat.Libraries;
import std;

fluid::RealMatrix MapLayout::train(const DataSet& descriptors, const std::function<bool()>& shouldStop) const
{
    const fluid::index mostNeighbours = std::max(static_cast<fluid::index>(1), descriptors.size() - 1);
    const fluid::index neighbours     = std::clamp(static_cast<fluid::index>(neighbourCount), static_cast<fluid::index>(1), mostNeighbours);

    std::random_device device;

    std::mt19937_64 random(seed.value_or(device()));

    fluid::algorithm::SpectralEmbedding spectralEmbedding;

    Eigen::SparseMatrix<double> graph = buildGraph(descriptors, neighbours, shouldStop);

    jassert(descriptors.size() >= 2);

    if (shouldStop()) {
        return {};
    }

    const Curve curve = fitCurve();

    Eigen::ArrayXXd embedding = normalizeEmbedding(spectralEmbedding.train(graph, dimensionCount), random);

    const Edges edges = sampleEdges(graph);

    const Eigen::ArrayXd epochsPerNegativeSample = edges.epochsPerSample / negativeSampleRate;

    const std::uniform_int_distribution<fluid::index> randomPoint(0, embedding.rows() - 1);

    Descent descent { embedding, edges, curve, random, randomPoint, epochsPerNegativeSample, edges.epochsPerSample, epochsPerNegativeSample, learningRate };

    optimizeLayout(descent, shouldStop);

    if (shouldStop()) {
        return {};
    }

    return fluid::RealMatrix(fluid::algorithm::_impl::asFluid(embedding));
}

juce::String MapLayout::settingsError() const
{
    if (neighbourCount < minimumNeighbourCount || neighbourCount > maximumNeighbourCount) {
        return "The neighbour count must be between " + juce::String(minimumNeighbourCount) + " and " + juce::String(maximumNeighbourCount);
    }

    if (iterationCount < 1 || iterationCount > maximumIterationCount || ! (learningRate > 0.0 && learningRate <= 1.0)) {
        return "The map's iteration count or learning rate is out of range";
    }

    if (! (minimumDistance >= 0.0 && minimumDistance <= maximumMinimumDistance)) {
        return "The minimum distance must be between 0 and " + juce::String(maximumMinimumDistance);
    }

    return {};
}

Eigen::SparseMatrix<double> MapLayout::buildGraph(const DataSet& descriptors, fluid::index neighbours, const std::function<bool()>& shouldStop) const
{
    Eigen::ArrayXXd distances = Eigen::ArrayXXd::Zero(descriptors.size(), neighbours);

    Eigen::SparseMatrix<double> graph = linkNeighbours(descriptors, distances, shouldStop);
    Eigen::SparseMatrix<double> transposed;

    Eigen::ArrayXd sigma;

    if (shouldStop()) {
        return graph;
    }

    sigma = findSigma(distances, neighbours);

    for (fluid::index outer = 0; outer < graph.outerSize(); ++outer) {
        for (Eigen::SparseMatrix<double>::InnerIterator edge(graph, outer); edge; ++edge) {
            edge.valueRef() = std::exp(-(edge.value() - distances(edge.row(), 0)) / sigma(edge.row()));
        }
    }

    transposed = graph.transpose();
    graph      = (graph + transposed) - graph.cwiseProduct(transposed);

    return graph;
}

Eigen::SparseMatrix<double> MapLayout::linkNeighbours(const DataSet& descriptors, Eigen::ArrayXXd& distances, const std::function<bool()>& shouldStop) const
{
    const fluid::index pointCount = descriptors.size();
    const fluid::index neighbours = distances.cols();

    const auto data = descriptors.getData();

    fluid::FluidTensor<std::string, 1> pointIds(pointCount);

    fluid::algorithm::KDTree tree;

    Eigen::SparseMatrix<double> graph(pointCount, pointCount);

    for (fluid::index point = 0; point < pointCount; ++point) {
        pointIds(point) = std::to_string(point);
    }

    tree = fluid::algorithm::KDTree(DataSet(pointIds, data));

    graph.reserve(pointCount * neighbours);

    for (fluid::index point = 0; point < pointCount && ! shouldStop(); ++point) {
        auto [nearestDistances, nearestIds] = tree.kNearest(data.row(point), neighbours + 1);

        for (fluid::index neighbour = 0; neighbour < neighbours; ++neighbour) {
            const std::size_t position = static_cast<std::size_t>(neighbour + 1);

            const fluid::index other = std::stoi(*nearestIds[position]);

            distances(point, neighbour) = nearestDistances[position];
            graph.insert(point, other)  = nearestDistances[position];
        }
    }

    return graph;
}

Eigen::ArrayXd MapLayout::findSigma(const Eigen::ArrayXXd& distances, fluid::index neighbours) const
{
    const double target = std::log2(neighbours);

    Eigen::ArrayXd sigma = Eigen::ArrayXd::Zero(distances.rows());

    for (fluid::index point = 0; point < distances.rows(); ++point) {
        sigma(point) = searchSigma(distances, point, target);
    }

    return sigma;
}

Eigen::ArrayXXd MapLayout::normalizeEmbedding(const Eigen::ArrayXXd& embedding, std::mt19937_64& random) const
{
    const double expansion = embeddingExtent / embedding.abs().maxCoeff();

    std::normal_distribution noiseDistribution(0.0, separationNoise);

    const auto noise = Eigen::ArrayXXd::NullaryExpr(embedding.rows(), embedding.cols(), [&noiseDistribution, &random] { return noiseDistribution(random); });

    Eigen::ArrayXXd result = (embedding * expansion) + noise;

    const Eigen::ArrayXd minimum = result.colwise().minCoeff();
    const Eigen::ArrayXd maximum = result.colwise().maxCoeff();
    const Eigen::ArrayXd range   = (maximum - minimum).max(fluid::algorithm::epsilon);

    result = (result.rowwise() - minimum.transpose());
    result = result.rowwise() / range.transpose();

    return embeddingExtent * result;
}

double MapLayout::searchSigma(const Eigen::ArrayXXd& distances, fluid::index point, double target) const
{
    const double nearest = distances(point, 0);

    double low    = 0.0;
    double high   = fluid::algorithm::infinity;
    double middle = 1.0;

    for (int iteration = 0; iteration < sigmaIterationCount; ++iteration) {
        double probabilitySum = 0.0;

        for (fluid::index neighbour = 1; neighbour < distances.cols(); ++neighbour) {
            const double distance = distances(point, neighbour) - nearest;

            if (distance <= 0) {
                probabilitySum += 1.0;
            } else {
                probabilitySum += std::exp(-(distance / middle));
            }
        }

        if (std::abs(probabilitySum - target) < sigmaTolerance) {
            break;
        }

        if (probabilitySum > target) {
            high   = middle;
            middle = (low + high) / 2.0;
        } else if (high == fluid::algorithm::infinity) {
            low    = middle;
            middle = middle * 2;
        } else {
            low    = middle;
            middle = (low + high) / 2.0;
        }
    }

    return middle;
}

MapLayout::Curve MapLayout::fitCurve() const
{
    using AbDifference = Eigen::NumericalDiff<AbCurve>;

    AbCurve abCurve(minimumDistance);

    AbDifference abDifference(abCurve);

    Eigen::LevenbergMarquardt<AbDifference> abFit(abDifference);

    Eigen::VectorXd ab = Eigen::VectorXd::Ones(2);

    abFit.minimize(ab);

    return { ab(0), ab(1) };
}

MapLayout::Edges MapLayout::sampleEdges(Eigen::SparseMatrix<double>& graph) const
{
    Edges edges;

    fluid::index entry = 0;

    graph.makeCompressed();

    edges.heads.resize(graph.nonZeros());
    edges.tails.resize(graph.nonZeros());
    edges.epochsPerSample.resize(graph.nonZeros());

    const double maximumWeight = graph.coeffs().maxCoeff();

    for (fluid::index outer = 0; outer < graph.outerSize(); ++outer) {
        for (Eigen::SparseMatrix<double>::InnerIterator edge(graph, outer); edge; ++edge) {
            edges.heads(entry)           = static_cast<int>(edge.row());
            edges.tails(entry)           = static_cast<int>(edge.col());
            edges.epochsPerSample(entry) = 1.0 / (edge.value() / maximumWeight);
            entry                       += 1;
        }
    }

    edges.epochsPerSample = (edges.epochsPerSample == 0).select(-1, edges.epochsPerSample);

    return edges;
}

void MapLayout::optimizeLayout(Descent& descent, const std::function<bool()>& shouldStop) const
{
    const Eigen::ArrayXd& epochsPerSample = descent.edges.epochsPerSample;

    for (fluid::index epoch = 0; epoch < iterationCount; ++epoch) {
        const double progress = static_cast<double>(epoch) / static_cast<double>(iterationCount);

        if (shouldStop()) {
            return;
        }

        for (fluid::index edge = 0; edge < epochsPerSample.size(); ++edge) {
            if (descent.nextEpoch(edge) <= epoch) {
                moveEdge(descent, edge, epoch);
            }
        }

        descent.alpha = learningRate * (1.0 - progress);
    }
}

void MapLayout::moveEdge(Descent& descent, fluid::index edge, fluid::index epoch) const
{
    const int head = descent.edges.heads(edge);
    const int tail = descent.edges.tails(edge);

    const double a = descent.curve.a;
    const double b = descent.curve.b;

    const MapPoint bound = MapPoint::Constant(gradientBound);

    MapPoint current = descent.embedding.row(head);
    MapPoint other   = descent.embedding.row(tail);

    const double squaredDistance = (current - other).square().sum();

    double coefficient = 0.0;

    if (squaredDistance > 0) {
        coefficient  = -2.0 * a * b * std::pow(squaredDistance, b - 1.0);
        coefficient /= a * std::pow(squaredDistance, b) + 1.0;
    }

    const MapPoint gradient = (coefficient * (current - other)).cwiseMin(bound).cwiseMax(-bound);

    current += gradient * descent.alpha;
    other   += -gradient * descent.alpha;

    descent.nextEpoch(edge) += descent.edges.epochsPerSample(edge);

    const fluid::index negativeCount = static_cast<fluid::index>((epoch - descent.nextNegativeEpoch(edge)) / descent.epochsPerNegativeSample(edge));

    pushAway(descent, head, negativeCount, current);

    descent.nextNegativeEpoch(edge) += static_cast<double>(negativeCount) * descent.epochsPerNegativeSample(edge);

    descent.embedding.row(head) = current;
    descent.embedding.row(tail) = other;
}

void MapLayout::pushAway(Descent& descent, int head, fluid::index negativeCount, MapPoint& current) const
{
    const double a = descent.curve.a;
    const double b = descent.curve.b;

    const MapPoint bound = MapPoint::Constant(gradientBound);

    for (fluid::index negative = 0; negative < negativeCount; ++negative) {
        const fluid::index negativeIndex = descent.randomPoint(descent.random);

        if (negativeIndex == head) {
            continue;
        }

        const MapPoint negativePoint   = descent.embedding.row(negativeIndex);
        const double   squaredDistance = (current - negativePoint).square().sum();

        MapPoint gradient = bound;

        if (squaredDistance > 0) {
            double coefficient = 2.0 * b;

            coefficient /= (repulsionFloor + squaredDistance) * (a * std::pow(squaredDistance, b) + 1);
            gradient     = (coefficient * (current - negativePoint)).cwiseMin(bound).cwiseMax(-bound);
        }

        current += gradient * descent.alpha;
    }
}

MapLayout::AbCurve::AbCurve(double minimumDistance)
{
    distances = Eigen::ArrayXd::LinSpaced(ValuesAtCompileTime, 0.0, 3.0);
    targets   = (distances <= minimumDistance).select(1, (-distances + minimumDistance).exp());
}

int MapLayout::AbCurve::operator()(const Eigen::VectorXd& ab, Eigen::VectorXd& residuals) const
{
    residuals = targets - (1 / (1 + ab(0) * distances.pow(2 * ab(1))));

    return 0;
}

int MapLayout::AbCurve::values() const
{
    return ValuesAtCompileTime;
}

int MapLayout::AbCurve::inputs() const
{
    return InputsAtCompileTime;
}
