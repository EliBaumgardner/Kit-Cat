export module KitCat.Processor:Parameters;

import "JuceKit/JuceProcessor.h";
import std;

/*
    Parameters defines the range, units and starting value of each control so the plugin and the
    music application agree. The application can automate live settings by changing them as a song
    plays. The controls that divide recordings and build the map are excluded because they take
    effect only during a new analysis.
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
