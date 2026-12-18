#include "UI/ParameterPanel.h"
#include "State/Parameters.h"
#include "State/StateIdentifiers.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <array>
#include <vector>

ParameterPanel::ParameterPanel(juce::ValueTree settings, juce::UndoManager& undoManager)
    : ArsNovaUI::Bar         (Orientation::Vertical, ArsNovaUI::Theme::contentInsetRatio),
      resizer                (ArsNovaUI::PanelResizer::Edge::Left),
      settings               (settings),
      undoManager            (undoManager),
      slicingModeSelector    (undoManager),
      metricSelector         (undoManager),

      thresholdEditor        (undoManager),
      minimumSliceEditor     (undoManager),
      grainSizeEditor        (undoManager),
      grainHopEditor         (undoManager),
      coefficientEditor      (undoManager),
      neighbourEditor        (undoManager),
      minimumDistanceEditor  (undoManager),
      gateThresholdEditor    (undoManager),
      pitchWeightEditor      (undoManager),
      candidateCountEditor   (undoManager),
      repetitionPenaltyEditor(undoManager),
      fadeEditor             (undoManager),
      lengthEditor           (undoManager)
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

    formatEditors();

    fillSelectors();

    liveMatchingSwitch.isOn     = parameterValue(StateIdentifiers::LiveMatchingEnabled) > 0.5f;
    liveMatchingSwitch.onToggle = [this](bool enabled) { writeParameter(StateIdentifiers::LiveMatchingEnabled, enabled ? 1.0f : 0.0f); };
    liveMatchingSwitch.setTitle("Match live input");

    this->settings.addListener(this);

    addAndMakeVisible(analysisHeading);
    addAndMakeVisible(slicingModeLabel);
    addAndMakeVisible(slicingModeSelector);
    addAndMakeVisible(thresholdEditor);
    addAndMakeVisible(metricLabel);
    addAndMakeVisible(metricSelector);
    addAndMakeVisible(minimumSliceEditor);
    addAndMakeVisible(grainSizeEditor);
    addAndMakeVisible(grainHopEditor);
    addAndMakeVisible(coefficientEditor);
    addAndMakeVisible(neighbourEditor);
    addAndMakeVisible(minimumDistanceEditor);
    addAndMakeVisible(liveMatchingHeading);
    addAndMakeVisible(liveMatchingLabel);
    addAndMakeVisible(liveMatchingSwitch);
    addAndMakeVisible(gateThresholdEditor);
    addAndMakeVisible(pitchWeightEditor);
    addAndMakeVisible(candidateCountEditor);
    addAndMakeVisible(repetitionPenaltyEditor);
    addAndMakeVisible(playbackHeading);
    addAndMakeVisible(fadeEditor);
    addAndMakeVisible(lengthEditor);
    addAndMakeVisible(resizer);
}

void ParameterPanel::resized()
{
    const int rowHeight = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuRowHeightRatio);
    const int spacing   = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuSpacingRatio);

    const std::array<ArsNovaUI::CaptionLabel*, 3> headings { &analysisHeading, &liveMatchingHeading, &playbackHeading };

    const std::array<ArsNovaUI::LabeledEditor*, 13> editors { &thresholdEditor, &minimumSliceEditor, &grainSizeEditor, &grainHopEditor, &coefficientEditor, &neighbourEditor, &minimumDistanceEditor,
                                                              &gateThresholdEditor, &pitchWeightEditor, &candidateCountEditor, &repetitionPenaltyEditor,
                                                              &fadeEditor, &lengthEditor };

    const std::array<std::vector<juce::Component*>, 3> sectionRows { std::vector<juce::Component*> { &slicingModeSelector, &thresholdEditor, &metricSelector, &minimumSliceEditor, &grainSizeEditor, &grainHopEditor,
                                                                                                       &coefficientEditor, &neighbourEditor, &minimumDistanceEditor },
                                                                     std::vector<juce::Component*> { &liveMatchingSwitch, &gateThresholdEditor, &pitchWeightEditor,
                                                                                                       &candidateCountEditor, &repetitionPenaltyEditor },
                                                                     std::vector<juce::Component*> { &fadeEditor, &lengthEditor } };

    juce::Rectangle<int> bounds = getLocalBounds().reduced(ArsNovaUI::Theme::windowGutter);

    scrollOffset = juce::jlimit(0, juce::jmax(0, contentHeight - bounds.getHeight()), scrollOffset);

    int top = bounds.getY() - scrollOffset;

    resizer.setBounds(getLocalBounds().removeFromLeft(ArsNovaUI::Theme::windowGutter));

    for (ArsNovaUI::LabeledEditor* editor : editors) {
        editor->editor.setFontHeight(ArsNovaUI::Theme::textHeight);
        editor->labelWidth = labelWidth;
        editor->gap        = spacing;
    }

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

    contentHeight = top - sectionGap - bounds.getY() + scrollOffset;

    slicingModeLabel.setBounds(slicingModeSelector.getBounds().withWidth(labelWidth));
    slicingModeSelector.setBounds(slicingModeSelector.getBounds().withTrimmedLeft(labelWidth + spacing));
    metricLabel.setBounds(metricSelector.getBounds().withWidth(labelWidth));
    metricSelector.setBounds(metricSelector.getBounds().withTrimmedLeft(labelWidth + spacing));
    liveMatchingLabel.setBounds(liveMatchingSwitch.getBounds().withWidth(labelWidth));
    liveMatchingSwitch.setBounds(liveMatchingSwitch.getBounds().withTrimmedLeft(labelWidth + spacing).withWidth(toggleWidth));
}

void ParameterPanel::paintOverBar(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    for (const juce::Rectangle<int>& section : sectionBounds) {
        lookAndFeel.drawPane(graphics, section.toFloat());
    }
}

void ParameterPanel::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    scrollOffset -= juce::roundToInt(wheel.deltaY * wheelScrollDistance);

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
        liveMatchingSwitch.isOn = parameterValue(id) > 0.5f;

        liveMatchingSwitch.repaint();
    }
}

void ParameterPanel::formatEditors()
{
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
        const Parameters::Spec& spec = Parameters::find(*id);

        std::unique_ptr<ArsNovaUI::NumberFormat> format = std::make_unique<ArsNovaUI::NumberFormat>(spec.lowest, spec.highest, spec.decimalPlaces);

        format->suffix = spec.suffix;

        editor->editor.setFormat(std::move(format));
        editor->editor.bindEditor(Parameters::parameterTree(settings, *id), Parameters::valueProperty);
        editor->setTitle(spec.name);
    }

    grainSizeEditor.editor.setTooltip("How long each slice is in Granular mode");
    grainHopEditor.editor.setTooltip("How far apart slices start in Granular mode");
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

    slicingModeSelector.onItemSelected = [this](int itemId) { writeParameter(StateIdentifiers::SlicingMode, static_cast<float>(itemId - 1)); };
    metricSelector.onItemSelected      = [this](int itemId) { writeParameter(StateIdentifiers::OnsetMetric, static_cast<float>(itemId - 1)); };

    showChoice(StateIdentifiers::SlicingMode);
    showChoice(StateIdentifiers::OnsetMetric);
}

void ParameterPanel::showChoice(const juce::Identifier& id)
{
    ArsNovaUI::ItemSelector& selector = id == StateIdentifiers::SlicingMode ? slicingModeSelector : metricSelector;

    selector.setSelectedItem(juce::roundToInt(parameterValue(id)) + 1);
}

void ParameterPanel::writeParameter(const juce::Identifier& id, float value)
{
    juce::ValueTree parameter = Parameters::parameterTree(settings, id);

    if (parameter.isValid()) {
        parameter.setProperty(Parameters::valueProperty, value, &undoManager);
    }
}

float ParameterPanel::parameterValue(const juce::Identifier& id) const
{
    const juce::ValueTree parameter = Parameters::parameterTree(settings, id);

    return parameter.isValid() ? static_cast<float>(parameter[Parameters::valueProperty]) : Parameters::find(id).defaultValue;
}
