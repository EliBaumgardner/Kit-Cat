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
    FluCoMa.h makes the sound analysis functions from FluCoMa and the matrix types from Eigen
    available through one import. JuceProcessor comes first because JUCE and the analysis
    libraries use some of the same Apple system headers. Files such as UMAP.hpp that define
    non-inline functions stay with their one caller to avoid duplicate definitions.
*/
