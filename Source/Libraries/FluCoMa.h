#pragma once

import std;

import "JuceKit/JuceProcessor.h";

#include <Eigen/Core>
#include <Eigen/SparseCore>
#include <unsupported/Eigen/NonLinearOptimization>
#include <unsupported/Eigen/NumericalDiff>

#include <flucoma/algorithms/public/DCT.hpp>
#include <flucoma/algorithms/public/KDTree.hpp>
#include <flucoma/algorithms/public/MelBands.hpp>
#include <flucoma/algorithms/public/OnsetSegmentation.hpp>
#include <flucoma/algorithms/public/STFT.hpp>
#include <flucoma/algorithms/public/YINFFT.hpp>
#include <flucoma/algorithms/util/AlgorithmUtils.hpp>
#include <flucoma/algorithms/util/FFT.hpp>
#include <flucoma/algorithms/util/SpectralEmbedding.hpp>
#include <flucoma/data/FluidDataSet.hpp>
#include <flucoma/data/FluidMemory.hpp>
#include <flucoma/data/TensorTypes.hpp>

/*
    FluCoMa.h brings the audio analysis algorithms and Eigen matrix types used by Kit-Cat into one
    header unit. Importing JUCE first lets both libraries share the same Apple system declarations.
    The UMAP reference implementation stays in the comparison test because one of its dependencies
    defines a function that would otherwise be linked twice.
*/
