module KitCat.Editor;

ParameterPanel::ParameterPanel(juce::ValueTree settings, juce::UndoManager& undoManager)
    : KitUI::Bar (Orientation::Vertical, KitUI::Theme::contentInsetRatio),
      resizer    (KitUI::PanelResizer::Edge::Left),
      settings   (settings),
      undoManager(undoManager)
{
    resizer.panelSize = defaultWidth;

    addAnalysisRows();

    addLiveMatchingRows();

    addNumberRow(playbackView, "Crossfade", StateIdentifiers::FadeMilliseconds);
    addNumberRow(playbackView, "Slice length", StateIdentifiers::LengthMilliseconds);

    configureSection(analysisView,     "Analysis",            sectionBar.analysisIcon);
    configureSection(liveMatchingView, "Live input matching", sectionBar.liveMatchingIcon);
    configureSection(playbackView,     "Playback",            sectionBar.playbackIcon);

    for (SectionView* const view : { &analysisView, &liveMatchingView, &playbackView }) {
        content.addChildComponent(view->heading);
        content.addChildComponent(view->rows);
    }

    addAndMakeVisible(content);
    addAndMakeVisible(sectionBar);
    addAndMakeVisible(resizer);

    openSection(Section::Analysis);
}

void ParameterPanel::resized()
{
    const int gutter = KitUI::Theme::windowGutter;

    juce::Rectangle<int> bounds = getLocalBounds();

    resizer.setBounds(bounds.removeFromLeft(KitUI::PanelResizer::thickness));
    sectionBar.setBounds(bounds.removeFromLeft(sectionBarWidth));
    content.setBounds(bounds);

    const juce::Rectangle<int> visibleArea = content.getLocalBounds().withTrimmedLeft(sectionGap).withTrimmedRight(gutter).reduced(0, gutter);

    const int sectionWidth   = juce::jmax(visibleArea.getWidth(), narrowestSectionWidth);
    const int greatestOffset = juce::jmax(0, contentHeight - visibleArea.getHeight());

    scrollOffset  = juce::jlimit(0, greatestOffset, scrollOffset);
    contentHeight = placeSection(visibleArea.withLeft(visibleArea.getRight() - sectionWidth));
}

void ParameterPanel::openSection(std::optional<Section> section)
{
    shown = section;

    if (section.has_value()) {
        lastShown = *section;
    }

    sectionBar.analysisIcon    .setSelected(shown == Section::Analysis);
    sectionBar.liveMatchingIcon.setSelected(shown == Section::LiveMatching);
    sectionBar.playbackIcon    .setSelected(shown == Section::Playback);

    scrollOffset = 0;

    content.setVisible(shown.has_value());

    resized();
    repaint();
    sectionBar.repaint();

    if (onSectionChanged) {
        onSectionChanged();
    }
}

void ParameterPanel::paintOverBar(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const juce::Rectangle<float> pane = shownBounds.translated(content.getX(), content.getY()).toFloat();

    const float headerDividerY = pane.getY() + KitUI::Theme::barHeight;

    if (! shown.has_value()) {
        return;
    }

    graphics.reduceClipRegion(content.getBounds());

    lookAndFeel.drawPane(graphics, pane);

    graphics.setColour(lookAndFeel.borderColour);
    graphics.fillRect(pane.getX(), headerDividerY, pane.getWidth(), KitUI::Theme::borderThickness);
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

void ParameterPanel::addAnalysisRows()
{
    addSelectorRow(analysisView, "Slicing mode", slicingModeSelector, StateIdentifiers::SlicingMode);

    addNumberRow(analysisView, "Onset threshold", StateIdentifiers::OnsetThreshold);

    addSelectorRow(analysisView, "Onset metric", metricSelector, StateIdentifiers::OnsetMetric);

    addNumberRow(analysisView, "Shortest slice (hops)", StateIdentifiers::MinimumSliceFrames);
    addNumberRow(analysisView, "Grain size", StateIdentifiers::GrainSizeMilliseconds, "How long each slice is in Granular mode");
    addNumberRow(analysisView, "Grain hop", StateIdentifiers::GrainHopMilliseconds, "How far apart slices start in Granular mode");
    addNumberRow(analysisView, "MFCC coefficients", StateIdentifiers::CoefficientCount);
    addNumberRow(analysisView, "Map neighbours", StateIdentifiers::NeighbourCount);
    addNumberRow(analysisView, "Map minimum distance", StateIdentifiers::MinimumDistance);

    metricSelector.setTooltip("How onsets are detected");
}

void ParameterPanel::addLiveMatchingRows()
{
    KitUI::PropertyPanel::Row& switchRow = liveMatchingView.rows.addRow("Match live input", liveMatchingSwitch);

    switchRow.caption.tone      = KitUI::CaptionLabel::Tone::Soft;
    switchRow.placement         = KitUI::PropertyPanel::Placement::BesideCaption;
    switchRow.controlWidth      = toggleWidth;
    switchRow.controlIndent     = KitUI::PropertyPanel::rowInset;
    liveMatchingSwitch.isOn     = parameterValue(StateIdentifiers::LiveMatchingEnabled) > Parameters::onThreshold;
    liveMatchingSwitch.onToggle = [this](bool enabled) { writeParameter(StateIdentifiers::LiveMatchingEnabled, static_cast<float>(enabled)); };

    addNumberRow(liveMatchingView, "Input gate", StateIdentifiers::InputGateThreshold);
    addNumberRow(liveMatchingView, "Pitch weight", StateIdentifiers::PitchWeight);
    addNumberRow(liveMatchingView, "Variation (Top-K)", StateIdentifiers::CandidateCount);
    addNumberRow(liveMatchingView, "Repetition penalty", StateIdentifiers::RepetitionPenalty);
}

void ParameterPanel::configureSection(SectionView& view, const juce::String& heading, KitUI::IconButton& icon)
{
    view.rows.captionWidth = captionWidth;
    view.heading.fontStyle = KitUI::Theme::FontStyle::SemiBold;
    view.heading.tone      = KitUI::CaptionLabel::Tone::Strong;
    view.heading.setText(heading, juce::dontSendNotification);

    icon.onClick = [this, section = view.section] {
        if (shown == section) {
            openSection(std::nullopt);
        } else {
            openSection(section);
        }
    };
}

void ParameterPanel::addSelectorRow(SectionView& view, const juce::String& caption, KitUI::ItemSelector& selector, const juce::Identifier& id)
{
    const juce::StringArray choices = Parameters::choicesFor(id);

    KitUI::PropertyPanel::Row& row = view.rows.addRow(caption, selector);

    row.caption.tone  = KitUI::CaptionLabel::Tone::Soft;
    row.controlIndent = KitUI::PropertyPanel::rowInset;

    for (int choice = 0; choice < choices.size(); ++choice) {
        selector.addItem(choice + 1, choices[choice]);
    }

    selector.look = KitUI::ItemSelector::Look::Flat;

    selector.onItemSelected = [this, &id](int itemId) {
        const float choice = static_cast<float>(itemId - 1);

        writeParameter(id, choice);
    };

    showChoice(id);
}

void ParameterPanel::addNumberRow(SectionView& view, const juce::String& caption, const juce::Identifier& id, const juce::String& tooltip)
{
    const Parameters::Spec& spec = Parameters::find(id);

    const juce::ValueTree parameter = settings.getChildWithProperty(Parameters::idProperty, id.toString());

    const int selectorInset = juce::roundToInt(KitUI::PropertyPanel::rowHeight * KitUI::ItemSelector::selectorInsetRatio);

    const KitUI::NumberRange range { .minimum = spec.lowest, .maximum = spec.highest, .decimalPlaces = spec.decimalPlaces, .suffix = spec.suffix };

    KitUI::ValueEditor& editor = *numberEditors.emplace_back(std::make_unique<KitUI::ValueEditor>(undoManager));

    KitUI::PropertyPanel::Row& row = view.rows.addNumberRow(caption, editor, range);

    row.caption.tone  = KitUI::CaptionLabel::Tone::Soft;
    row.controlIndent = KitUI::PropertyPanel::rowInset + selectorInset;

    editor.bindEditor(parameter, Parameters::valueProperty);
    editor.setJustification(juce::Justification::centredLeft);
    editor.setTitle(spec.name);
    editor.setTooltip(tooltip);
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
        parameter.setProperty(Parameters::valueProperty, value, JuceKit::Edit::join(undoManager));
    }
}

int ParameterPanel::placeSection(juce::Rectangle<int> bounds)
{
    int height = 0;

    shownBounds = {};

    for (SectionView* const view : { &analysisView, &liveMatchingView, &playbackView }) {
        const bool isShown = shown == view->section;

        view->heading.setVisible(isShown);
        view->rows.setVisible(isShown);

        if (! isShown) {
            continue;
        }

        height      = KitUI::Theme::barHeight + sectionInset * 2 + view->rows.fullHeight();
        shownBounds = bounds.withY(bounds.getY() - scrollOffset).withHeight(height);

        juce::Rectangle<int> pane = shownBounds;

        view->heading.setBounds(pane.removeFromTop(KitUI::Theme::barHeight).reduced(sectionInset, 0));
        view->rows.setBounds(pane.reduced(sectionInset));
    }

    return height;
}

float ParameterPanel::parameterValue(const juce::Identifier& id) const
{
    const juce::ValueTree parameter = settings.getChildWithProperty(Parameters::idProperty, id.toString());

    if (! parameter.isValid()) {
        return Parameters::find(id).defaultValue;
    }

    return static_cast<float>(parameter[Parameters::valueProperty]);
}
