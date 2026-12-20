export module KitCat.Editor:CorpusBar;

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import std;

import :PatchControls;

/*
    CorpusBar is the bar along the top of the window. Its buttons load a sample or a folder, analyse
    it again and open the settings menu, patchControls names, saves and opens patches, and
    statusLabel shows CorpusLoader's status.

    The button groups are drawn flat, without outlines, and a short divider stands in the gap
    between neighbouring groups, as in SequenceTree's bars.

    The buttons hold no logic. Each calls a callback that KitCatAudioProcessorEditor assigns:
    onLoad, onAnalyse or onSettings. PatchControls works the patch files through the processor
    itself, as it does in SequenceTree's title bar.

    The load and analyse buttons start the bar, patchControls follows them, and statusLabel takes
    the space between patchControls and the settings button. patchControls keeps its own width,
    set by the longest untitled name, whatever ParameterPanel's width: it belongs to this bar, not
    to the panel. The settings button ends a window gutter from the bar's right edge, level with
    the panel's sections.

    When the panel is fully retracted to its SectionBar, the editor sets retractedSettingsColumn to
    the span of the bar's icons in this bar's coordinates. The settings button keeps its pane and
    size and is centred on that span, so it sits in the icons' column.
*/

export class CorpusBar : public ArsNovaUI::Bar
{
public:
    explicit CorpusBar(KitCatAudioProcessor& processor);

    void resized () override;

    std::function<void()> onLoad;
    std::function<void()> onAnalyse;
    std::function<void()> onSettings;

    juce::Label statusLabel;

    PatchControls patchControls;

    std::optional<juce::Range<int>> retractedSettingsColumn;

private:
    void paintOverBar (juce::Graphics& graphics) override;

    ArsNovaUI::ButtonPane filePane;
    ArsNovaUI::ButtonPane settingsPane;

    std::array<int, 3> dividerPositions {};

    static constexpr float dividerHeightRatio = 0.6f;
};
