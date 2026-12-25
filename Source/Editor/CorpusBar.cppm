export module KitCat.Editor:CorpusBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import KitCat.Processor;
import std;


/*
    CorpusBar gives the user two ways to choose the sounds Kit-Cat plays. Loading a recording starts
    a new analysis. Opening a patch restores the instrument settings and key assignments as well, so
    Kit-Cat tries to reuse the saved analysis. The bar shows the progress or failure of either
    request.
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
