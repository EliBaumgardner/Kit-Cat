export module KitCat.Processor:Parameters;

import "JuceKit/JuceProcessor.h";
import std;

/*
    Parameters defines the controls Kit-Cat exposes to the host and which ones the host can
    automate. A change to pitch weighting can affect the next live match. Changing how the
    recordings are cut requires a new analysis, so those controls are excluded from automation.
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
