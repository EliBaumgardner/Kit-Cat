#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/ToggleSwitch.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Menus/ItemSelector.h>
#include <ArsNovaUI/PanelResizer.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

/*
    The panel of Kit-Cat's settings, in three sections drawn as panes: Analysis (slicing mode,
    onset threshold and metric, shortest slice, grain size and hop, MFCC coefficients, map
    neighbours and minimum distance), Live input matching (on or off, input gate, pitch weight,
    variation, repetition penalty) and Playback (crossfade and slice length).

    Every control edits a host parameter. The settings tree is the
    AudioProcessorValueTreeState's state, where each parameter's value is the "value" property
    of its PARAM child; each control writes that property through the undo manager, and the
    value tree state passes the change on to the parameter and the host. The value editors are
    bound to their children, and the selectors and the switch follow theirs through
    valueTreePropertyChanged, so every control shows an undo, an automation move and a restored
    state. Ranges, decimal places and suffixes come from the Parameters table. Analysis settings
    take effect at the next analysis, the others at once.

    resizer, on the left edge, reports drags to KitCatAudioProcessorEditor, which keeps the
    width between minimumWidth and maximumWidth. When the sections are taller than the panel,
    the mouse wheel or trackpad scrolls them by scrollOffset, kept within contentHeight.
*/

class ParameterPanel : public ArsNovaUI::Bar, private juce::ValueTree::Listener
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
