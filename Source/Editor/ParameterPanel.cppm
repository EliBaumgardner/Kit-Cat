export module KitCat.Editor:ParameterPanel;

import KitCat.Interface;
import std;

/*
    ParameterPanel is the panel beside the map that edits Kit-Cat's settings, in three sections:
    Analysis, Live input matching and Playback. Analysis settings take effect at the next analysis,
    the others at once.

    Each control writes its host parameter's PARAM child in the settings tree through the undo
    manager. The controls also listen to those children, so each one follows an undo, an automation
    move and a restored state. Ranges, decimal places and suffixes come from Parameters.

    resizer, on the left edge, reports drags to KitCatAudioProcessorEditor, which keeps the panel
    between minimumWidth and maximumWidth.
*/

export class ParameterPanel : public ArsNovaUI::Bar, private juce::ValueTree::Listener
{
public:
    ParameterPanel (juce::ValueTree settings, juce::UndoManager& undoManager);

    void resized () override;

    ArsNovaUI::PanelResizer resizer;

    static constexpr int defaultWidth        = 260;
    static constexpr int minimumWidth        = 220;
    static constexpr int maximumWidth        = 480;
    static constexpr int labelWidth          = 120;
    static constexpr int toggleWidth         = 40;
    static constexpr int sectionInset        = 8;
    static constexpr int sectionGap          = 8;
    static constexpr int wheelScrollDistance = 224;

private:
    void paintOverBar             (juce::Graphics& graphics) override;
    void mouseWheelMove           (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    void configureLabels ();
    void formatEditors   ();
    void bindEditor      (ArsNovaUI::LabeledEditor& editor, const juce::Identifier& id, int spacing);
    void configureSwitch ();
    void fillSelectors   ();
    void showChoice      (const juce::Identifier& id);
    void writeParameter  (const juce::Identifier& id, float value);

    [[nodiscard]] int   placeSections  (juce::Rectangle<int> bounds, int rowHeight, int spacing);
    [[nodiscard]] float parameterValue (const juce::Identifier& id) const;

    juce::ValueTree settings;

    juce::UndoManager& undoManager;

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

    std::array<juce::Rectangle<int>, 3> sectionBounds;

    int scrollOffset  = 0;
    int contentHeight = 0;
};
