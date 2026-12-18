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

    createLayout builds the AudioProcessorValueTreeState layout from the table. find gives the
    Spec for a key. parameterTree gives the PARAM child of an AudioProcessorValueTreeState state
    tree that holds a parameter's value, the child ParameterPanel binds its controls to. The
    choices of a Choice parameter are its item names, in order; its value is the index.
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

[[nodiscard]] const Spec& find (const juce::Identifier& id);

[[nodiscard]] juce::StringArray choicesFor (const juce::Identifier& id);

[[nodiscard]] juce::ValueTree parameterTree (const juce::ValueTree& state, const juce::Identifier& id);

[[nodiscard]] const std::array<Spec, 16>& all ();

inline const juce::Identifier parameterType { "PARAM" };
inline const juce::Identifier idProperty { "id" };
inline const juce::Identifier valueProperty { "value" };

constexpr int versionHint = 1;
}
