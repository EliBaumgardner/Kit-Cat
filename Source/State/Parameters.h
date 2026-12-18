#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

/*
    The one table of Kit-Cat's numeric, choice and on-off settings, from which the host
    parameters, their ranges and defaults, and the parameter panel's number formats all come.
    Each Spec names its StateIdentifiers key (also the parameter ID), the name a host shows, its
    Kind, range, default, the decimal places and suffix the panel shows, and whether a host may
    automate it: the analysis settings take effect only at the next analysis, so they are not
    automatable, while the live matching and playback settings are.

    Each range is what the step reading it accepts: SliceAnalysis::settingsError,
    MapLayout::settingsError, TargetMatcher::maximumCandidates and the player's fade, which never
    lasts less than a sample.

    createLayout builds the AudioProcessorValueTreeState layout from specs. find gives the Spec
    for a key. A parameter's value sits in the valueProperty of the PARAM child (parameterType)
    of an AudioProcessorValueTreeState state tree whose idProperty is the parameter's ID, the
    child ParameterPanel binds its controls to. The choices of a Choice parameter are its item
    names, in order; its value is the index. A Bool parameter is on above onThreshold.
*/

namespace Parameters
{
enum class Kind
{
    Float,
    Int,
    Bool,
    Choice
};

struct Spec
{
    const juce::Identifier& id;

    const char* name;

    Kind kind;

    float lowest;
    float highest;
    float defaultValue;

    int decimalPlaces;

    const char* suffix;

    bool automatable;
};

[[nodiscard]] juce::AudioProcessorValueTreeState::ParameterLayout createLayout ();

[[nodiscard]] const Spec&        find       (const juce::Identifier& id);
[[nodiscard]] juce::StringArray choicesFor (const juce::Identifier& id);

constexpr int specCount   = 16;
constexpr int versionHint = 1;

constexpr float onThreshold = 0.5f;

extern const std::array<Spec, specCount> specs;

extern const juce::Identifier parameterType;
extern const juce::Identifier idProperty;
extern const juce::Identifier valueProperty;
}
