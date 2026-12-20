export module KitCat.Editor:ParameterPanel;

import "Libraries/JuceInterface.h";
import std;

import :SectionBar;

/*
    ParameterPanel lies over the right side of the map and edits Kit-Cat's settings, in three
    sections: Analysis, Live input matching and Playback. Analysis settings take effect at the next
    analysis, the others at once.

    The panel shows one section at a time. sectionBar, a slim column of icons beside resizer, picks
    it: clicking an icon opens that section, and clicking the open section's icon closes it, leaving
    only resizer and sectionBar. Each change calls onSectionChanged, so KitCatAudioProcessorEditor
    can give the panel closedWidth or the width last dragged. A section taller than the panel
    scrolls with the mouse wheel.

    A section is drawn as SequenceTree draws its menus: one pane, its heading in a header row with
    a divider beneath, and its controls in rows without outlines, separated by dividers.

    Each control writes its host parameter's PARAM child in the settings tree through the undo
    manager. The controls also listen to those children, so each one follows an undo, an automation
    move and a restored state. Ranges, decimal places and suffixes come from Parameters.

    resizer, on the left edge, reports drags to the editor, which keeps the panel between
    closedWidth and maximumWidth. Down to narrowestWidth the open section narrows with the panel;
    below it the section keeps that width, anchored on the right, and the edge slides over it.
    Dragging the edge of a closed panel opens the section shown last.
*/

export class ParameterPanel : public ArsNovaUI::Bar, private juce::ValueTree::Listener
{
public:
    ParameterPanel (juce::ValueTree settings, juce::UndoManager& undoManager);

    void resized () override;

    enum class Section { Analysis, LiveMatching, Playback };

    void openSection (std::optional<Section> section);

    [[nodiscard]] std::optional<Section> shownSection () const { return shown; }
    [[nodiscard]] Section                lastSection  () const { return lastShown; }

    ArsNovaUI::PanelResizer resizer;

    SectionBar sectionBar;

    std::function<void()> onSectionChanged;

    static constexpr int resizerWidth          = 4;
    static constexpr int sectionBarWidth       = ArsNovaUI::Theme::barHeight;
    static constexpr int sectionGap            = ArsNovaUI::Theme::windowGutter;
    static constexpr int narrowestSectionWidth = 164;
    static constexpr int closedWidth           = resizerWidth + sectionBarWidth;
    static constexpr int narrowestWidth        = closedWidth + sectionGap + narrowestSectionWidth + ArsNovaUI::Theme::windowGutter;
    static constexpr int defaultWidth          = 284;
    static constexpr int maximumWidth          = 324;
    static constexpr int labelWidth            = 92;
    static constexpr int toggleWidth           = 40;
    static constexpr int sectionInset          = 8;
    static constexpr int wheelScrollDistance   = 224;

private:
    void paintOverBar             (juce::Graphics& graphics) override;
    void mouseWheelMove           (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    void configureLabels   ();
    void formatEditors     ();
    void bindEditor        (ArsNovaUI::LabeledEditor& editor, const juce::Identifier& id, int spacing);
    void configureSwitch   ();
    void configureSections ();
    void fillSelectors     ();
    void showChoice        (const juce::Identifier& id);
    void writeParameter    (const juce::Identifier& id, float value);

    [[nodiscard]] int   placeSection   (juce::Rectangle<int> bounds, int rowHeight, int spacing);
    [[nodiscard]] float parameterValue (const juce::Identifier& id) const;

    juce::ValueTree settings;

    juce::UndoManager& undoManager;

    juce::Component content;

    ArsNovaUI::CaptionLabel analysisHeading;
    ArsNovaUI::CaptionLabel slicingModeLabel;
    ArsNovaUI::CaptionLabel metricLabel;
    ArsNovaUI::CaptionLabel liveMatchingHeading;
    ArsNovaUI::CaptionLabel liveMatchingLabel;
    ArsNovaUI::CaptionLabel playbackHeading;

    ArsNovaUI::ItemSelector slicingModeSelector { undoManager };
    ArsNovaUI::ItemSelector metricSelector { undoManager };

    ArsNovaUI::ToggleSwitch liveMatchingSwitch;

    ArsNovaUI::LabeledEditor thresholdEditor { undoManager };
    ArsNovaUI::LabeledEditor minimumSliceEditor { undoManager };
    ArsNovaUI::LabeledEditor grainSizeEditor { undoManager };
    ArsNovaUI::LabeledEditor grainHopEditor { undoManager };
    ArsNovaUI::LabeledEditor coefficientEditor { undoManager };
    ArsNovaUI::LabeledEditor neighbourEditor { undoManager };
    ArsNovaUI::LabeledEditor minimumDistanceEditor { undoManager };
    ArsNovaUI::LabeledEditor gateThresholdEditor { undoManager };
    ArsNovaUI::LabeledEditor pitchWeightEditor { undoManager };
    ArsNovaUI::LabeledEditor candidateCountEditor { undoManager };
    ArsNovaUI::LabeledEditor repetitionPenaltyEditor { undoManager };
    ArsNovaUI::LabeledEditor fadeEditor { undoManager };
    ArsNovaUI::LabeledEditor lengthEditor { undoManager };

    std::array<std::vector<juce::Component*>, 3> sectionRows;

    std::optional<Section> shown     = Section::Analysis;
    Section                lastShown = Section::Analysis;

    juce::Rectangle<int> shownBounds;

    std::vector<int> rowDividers;

    int headerDividerY = 0;

    int scrollOffset  = 0;
    int contentHeight = 0;
};
