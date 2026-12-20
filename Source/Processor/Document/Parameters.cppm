export module KitCat.Processor:Parameters;

import "Libraries/JuceProcessor.h";
import std;

/*
    Parameters is the one table of Kit-Cat's sixteen host parameters. Each Spec gives a parameter's
    ID, name, range and default, the decimal places and suffix ParameterPanel shows, and whether a
    host may automate it. Analysis settings take effect only at the next analysis, so they are not
    automatable.

    Each range is what the code reading the setting accepts, such as SliceAnalysis::settingsError.
    createLayout builds the AudioProcessorValueTreeState layout from specs. A parameter's value is
    the valueProperty of the PARAM child whose idProperty is the parameter's ID, and ParameterPanel
    binds its controls to that child.
*/

export namespace Parameters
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
