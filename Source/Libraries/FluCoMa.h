#pragma once

import std;

import "Libraries/JuceProcessor.h";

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
    FluCoMa is what Kit-Cat uses from the FluCoMa library and the Eigen headers it is built on:
    the spectral analysis (STFT, mel bands, DCT, pitch, onsets) and the KD-tree and spectral
    embedding the corpus map and live matching rest on. The build compiles it once as a header
    unit, and a file takes it with `import "Libraries/FluCoMa.h";` beside its JUCE import.

    A few FluCoMa headers define functions that are not inline (Normalization, Standardization and
    UMAP), which a header unit may not hold and which only one file of a program may include. The
    one file that uses each includes it itself, after importing this header so that the FluCoMa
    declarations it builds on are already visible: CorpusAnalysis.cpp the two scalers, in its
    global module fragment, and the map layout's tests UMAP.

    FluCoMa's FFT includes Apple's Accelerate, which reaches the same system headers JUCE does. The
    header imports JuceProcessor before its includes, so those system headers' include guards are
    already set and their declarations come only from JUCE's header unit; included again here,
    clang would refuse the second copy of each.
*/
