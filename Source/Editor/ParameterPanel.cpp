#include "Editor/ParameterPanel.h"
#include "Processor/Document/Parameters.h"
#include "Processor/Document/StateIdentifiers.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <array>
#include <vector>

ParameterPanel::ParameterPanel(juce::ValueTree settings, juce::UndoManager& undoManager)
    : ArsNovaUI::Bar         (Orientation::Vertical, ArsNovaUI::Theme::contentInsetRatio),
      resizer                (ArsNovaUI::PanelResizer::Edge::Left),
      settings               (settings),
      undoManager            (undoManager)
{
    const std::array<juce::Component*, 23> children { &analysisHeading, &slicingModeLabel, &slicingModeSelector, &thresholdEditor, &metricLabel, &metricSelector,
                                                      &minimumSliceEditor, &grainSizeEditor, &grainHopEditor, &coefficientEditor, &neighbourEditor, &minimumDistanceEditor,
                                                      &liveMatchingHeading, &liveMatchingLabel, &liveMatchingSwitch, &gateThresholdEditor, &pitchWeightEditor, &candidateCountEditor,
                                                      &repetitionPenaltyEditor, &playbackHeading, &fadeEditor, &lengthEditor, &resizer };

    configureLabels();

    formatEditors();

    fillSelectors();

    configureSwitch();

    this->settings.addListener(this);

    for (juce::Component* child : children) {
        addAndMakeVisible(child);
    }
}

void ParameterPanel::resized()
{
    const int rowHeight = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuRowHeightRatio);
    const int spacing   = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuSpacingRatio);

    const int controlIndent = labelWidth + spacing;

    const juce::Rectangle<int> bounds = getLocalBounds().reduced(ArsNovaUI::Theme::windowGutter);

    const juce::Rectangle<int> resizerBounds = getLocalBounds().removeFromLeft(ArsNovaUI::Theme::windowGutter);

    const int greatestOffset = juce::jmax(0, contentHeight - bounds.getHeight());

    scrollOffset = juce::jlimit(0, greatestOffset, scrollOffset);

    resizer.setBounds(resizerBounds);

    contentHeight = placeSections(bounds, rowHeight, spacing);

    slicingModeLabel.setBounds(slicingModeSelector.getBounds().withWidth(labelWidth));
    slicingModeSelector.setBounds(slicingModeSelector.getBounds().withTrimmedLeft(controlIndent));
    metricLabel.setBounds(metricSelector.getBounds().withWidth(labelWidth));
    metricSelector.setBounds(metricSelector.getBounds().withTrimmedLeft(controlIndent));
    liveMatchingLabel.setBounds(liveMatchingSwitch.getBounds().withWidth(labelWidth));
    liveMatchingSwitch.setBounds(liveMatchingSwitch.getBounds().withTrimmedLeft(controlIndent).withWidth(toggleWidth));
}

void ParameterPanel::paintOverBar(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    for (const juce::Rectangle<int>& section : sectionBounds) {
        lookAndFeel.drawPane(graphics, section.toFloat());
    }
}

void ParameterPanel::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    const int scrolled = juce::roundToInt(wheel.deltaY * wheelScrollDistance);

    juce::ignoreUnused(event);

    scrollOffset -= scrolled;

    resized();

    repaint();
}

void ParameterPanel::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property != Parameters::valueProperty || ! tree.hasType(Parameters::parameterType)) {
        return;
    }

    const juce::Identifier id = tree[Parameters::idProperty].toString();

    if (id == StateIdentifiers::OnsetMetric || id == StateIdentifiers::SlicingMode) {
        showChoice(id);
    }

    if (id == StateIdentifiers::LiveMatchingEnabled) {
        liveMatchingSwitch.isOn = parameterValue(id) > Parameters::onThreshold;

        liveMatchingSwitch.repaint();
    }
}

void ParameterPanel::configureLabels()
{
    const std::array<ArsNovaUI::CaptionLabel*, 3> headings { &analysisHeading, &liveMatchingHeading, &playbackHeading };

    const std::array<ArsNovaUI::CaptionLabel*, 16> softLabels { &slicingModeLabel, &metricLabel, &liveMatchingLabel, &thresholdEditor.label, &minimumSliceEditor.label, &grainSizeEditor.label, &grainHopEditor.label, &coefficientEditor.label, &neighbourEditor.label, &minimumDistanceEditor.label, &gateThresholdEditor.label, &pitchWeightEditor.label, &candidateCountEditor.label, &repetitionPenaltyEditor.label, &fadeEditor.label, &lengthEditor.label };

    analysisHeading.setText("Analysis", juce::dontSendNotification);
    slicingModeLabel.setText("Slicing mode", juce::dontSendNotification);
    thresholdEditor.label.setText("Onset threshold", juce::dontSendNotification);
    metricLabel.setText("Onset metric", juce::dontSendNotification);
    minimumSliceEditor.label.setText("Shortest slice (hops)", juce::dontSendNotification);
    grainSizeEditor.label.setText("Grain size", juce::dontSendNotification);
    grainHopEditor.label.setText("Grain hop", juce::dontSendNotification);
    coefficientEditor.label.setText("MFCC coefficients", juce::dontSendNotification);
    neighbourEditor.label.setText("Map neighbours", juce::dontSendNotification);
    minimumDistanceEditor.label.setText("Map minimum distance", juce::dontSendNotification);

    liveMatchingHeading.setText("Live input matching", juce::dontSendNotification);
    liveMatchingLabel.setText("Match live input", juce::dontSendNotification);
    gateThresholdEditor.label.setText("Input gate", juce::dontSendNotification);
    pitchWeightEditor.label.setText("Pitch weight", juce::dontSendNotification);
    candidateCountEditor.label.setText("Variation (Top-K)", juce::dontSendNotification);
    repetitionPenaltyEditor.label.setText("Repetition penalty", juce::dontSendNotification);

    playbackHeading.setText("Playback", juce::dontSendNotification);
    fadeEditor.label.setText("Crossfade", juce::dontSendNotification);
    lengthEditor.label.setText("Slice length", juce::dontSendNotification);

    for (ArsNovaUI::CaptionLabel* heading : headings) {
        heading->fontStyle = ArsNovaUI::Theme::FontStyle::SemiBold;
        heading->tone      = ArsNovaUI::CaptionLabel::Tone::Strong;
    }

    for (ArsNovaUI::CaptionLabel* caption : softLabels) {
        caption->tone = ArsNovaUI::CaptionLabel::Tone::Soft;
    }
}

void ParameterPanel::formatEditors()
{
    const int spacing = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuSpacingRatio);

    const std::array<std::pair<ArsNovaUI::LabeledEditor*, const juce::Identifier*>, 13> bindings { {
        { &thresholdEditor, &StateIdentifiers::OnsetThreshold },
        { &minimumSliceEditor, &StateIdentifiers::MinimumSliceFrames },
        { &grainSizeEditor, &StateIdentifiers::GrainSizeMilliseconds },
        { &grainHopEditor, &StateIdentifiers::GrainHopMilliseconds },
        { &coefficientEditor, &StateIdentifiers::CoefficientCount },
        { &neighbourEditor, &StateIdentifiers::NeighbourCount },
        { &minimumDistanceEditor, &StateIdentifiers::MinimumDistance },
        { &gateThresholdEditor, &StateIdentifiers::InputGateThreshold },
        { &pitchWeightEditor, &StateIdentifiers::PitchWeight },
        { &candidateCountEditor, &StateIdentifiers::CandidateCount },
        { &repetitionPenaltyEditor, &StateIdentifiers::RepetitionPenalty },
        { &fadeEditor, &StateIdentifiers::FadeMilliseconds },
        { &lengthEditor, &StateIdentifiers::LengthMilliseconds },
    } };

    for (const auto& [editor, id] : bindings) {
        bindEditor(*editor, *id, spacing);
    }

    grainSizeEditor.editor.setTooltip("How long each slice is in Granular mode");
    grainHopEditor.editor.setTooltip("How far apart slices start in Granular mode");
}

void ParameterPanel::bindEditor(ArsNovaUI::LabeledEditor& editor, const juce::Identifier& id, int spacing)
{
    const Parameters::Spec& spec = Parameters::find(id);

    const juce::ValueTree parameter = settings.getChildWithProperty(Parameters::idProperty, id.toString());

    std::unique_ptr<ArsNovaUI::NumberFormat> format = std::make_unique<ArsNovaUI::NumberFormat>(spec.lowest, spec.highest, spec.decimalPlaces);

    format->suffix = spec.suffix;

    editor.editor.setFormat(std::move(format));
    editor.editor.bindEditor(parameter, Parameters::valueProperty);
    editor.editor.setFontHeight(ArsNovaUI::Theme::textHeight);
    editor.setTitle(spec.name);

    editor.labelWidth = labelWidth;
    editor.gap        = spacing;
}

void ParameterPanel::configureSwitch()
{
    liveMatchingSwitch.isOn = parameterValue(StateIdentifiers::LiveMatchingEnabled) > Parameters::onThreshold;
    liveMatchingSwitch.setTitle("Match live input");

    liveMatchingSwitch.onToggle = [this](bool enabled) {
        float value = 0.0f;

        if (enabled) {
            value = 1.0f;
        }

        writeParameter(StateIdentifiers::LiveMatchingEnabled, value);
    };
}

void ParameterPanel::fillSelectors()
{
    const juce::StringArray modeNames   = Parameters::choicesFor(StateIdentifiers::SlicingMode);
    const juce::StringArray metricNames = Parameters::choicesFor(StateIdentifiers::OnsetMetric);

    for (int modeIndex = 0; modeIndex < modeNames.size(); ++modeIndex) {
        slicingModeSelector.addItem(modeIndex + 1, modeNames[modeIndex]);
    }

    for (int metricIndex = 0; metricIndex < metricNames.size(); ++metricIndex) {
        metricSelector.addItem(metricIndex + 1, metricNames[metricIndex]);
    }

    slicingModeSelector.setTitle("Slicing mode");
    metricSelector.setTitle("Onset metric");
    metricSelector.setTooltip("How onsets are detected");

    slicingModeSelector.onItemSelected = [this](int itemId) {
        const float choice = static_cast<float>(itemId - 1);

        writeParameter(StateIdentifiers::SlicingMode, choice);
    };

    metricSelector.onItemSelected = [this](int itemId) {
        const float choice = static_cast<float>(itemId - 1);

        writeParameter(StateIdentifiers::OnsetMetric, choice);
    };

    showChoice(StateIdentifiers::SlicingMode);
    showChoice(StateIdentifiers::OnsetMetric);
}

void ParameterPanel::showChoice(const juce::Identifier& id)
{
    const int itemId = juce::roundToInt(parameterValue(id)) + 1;

    if (id == StateIdentifiers::SlicingMode) {
        slicingModeSelector.setSelectedItem(itemId);
    } else {
        metricSelector.setSelectedItem(itemId);
    }
}

void ParameterPanel::writeParameter(const juce::Identifier& id, float value)
{
    juce::ValueTree parameter = settings.getChildWithProperty(Parameters::idProperty, id.toString());

    if (parameter.isValid()) {
        parameter.setProperty(Parameters::valueProperty, value, &undoManager);
    }
}

int ParameterPanel::placeSections(juce::Rectangle<int> bounds, int rowHeight, int spacing)
{
    const std::array<ArsNovaUI::CaptionLabel*, 3> headings { &analysisHeading, &liveMatchingHeading, &playbackHeading };

    const std::array<std::vector<juce::Component*>, 3> sectionRows { std::vector<juce::Component*> { &slicingModeSelector, &thresholdEditor, &metricSelector, &minimumSliceEditor, &grainSizeEditor, &grainHopEditor,
                                                                                                       &coefficientEditor, &neighbourEditor, &minimumDistanceEditor },
                                                                     std::vector<juce::Component*> { &liveMatchingSwitch, &gateThresholdEditor, &pitchWeightEditor,
                                                                                                       &candidateCountEditor, &repetitionPenaltyEditor },
                                                                     std::vector<juce::Component*> { &fadeEditor, &lengthEditor } };

    int top = bounds.getY() - scrollOffset;

    for (size_t section = 0; section < sectionRows.size(); ++section) {
        const int rowCount = static_cast<int>(sectionRows[section].size()) + 1;
        const int height   = rowCount * rowHeight + (rowCount - 1) * spacing + sectionInset * 2;

        juce::Rectangle<int> rowArea = bounds.withY(top).withHeight(height).reduced(sectionInset);

        sectionBounds[section] = rowArea.expanded(sectionInset);

        headings[section]->setBounds(rowArea.removeFromTop(rowHeight));

        for (juce::Component* row : sectionRows[section]) {
            rowArea.removeFromTop(spacing);
            row->setBounds(rowArea.removeFromTop(rowHeight));
        }

        top += height + sectionGap;
    }

    return top - sectionGap - bounds.getY() + scrollOffset;
}

float ParameterPanel::parameterValue(const juce::Identifier& id) const
{
    const juce::ValueTree parameter = settings.getChildWithProperty(Parameters::idProperty, id.toString());

    if (! parameter.isValid()) {
        return Parameters::find(id).defaultValue;
    }

    return static_cast<float>(parameter[Parameters::valueProperty]);
}
