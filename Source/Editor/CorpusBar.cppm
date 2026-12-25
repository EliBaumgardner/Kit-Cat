export module KitCat.Editor:CorpusBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import KitCat.Processor;
import std;


/*
    CorpusBar opens recordings and saved patches. Loading a recording starts a new analysis.
    Opening a patch restores the instrument's settings, key assignments and saved analysis
    together. The patch name has its own space in the bar so widening the settings panel does not
    shorten the name field.
*/

export class CorpusBar : public KitUI::Bar
{
public:
    explicit CorpusBar(KitCatAudioProcessor& processor);

    void resized () override;

    std::function<void()> onLoad;
    std::function<void()> onAnalyse;
    std::function<void()> onSettings;

    juce::Label statusLabel;

    KitUI::PatchControls patchControls;

    std::optional<juce::Range<int>> retractedSettingsColumn;

private:
    void paintOverBar (juce::Graphics& graphics) override;

    KitUI::ButtonPane filePane;
    KitUI::ButtonPane settingsPane;

    std::array<int, 3> dividerPositions {};

    static constexpr float dividerHeightRatio = 0.6f;
};
