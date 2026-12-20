module KitCat.Editor;

import KitCat.Interface;
import KitCat.Processor;
import std;

CorpusBar::CorpusBar(KitCatAudioProcessor& processor)
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio),
      patchControls  (processor, processor.patchFiles.patch, processor.patchFiles.patchFolder)
{
    filePane    .addButton(ArsNovaUI::IconLibrary::get().import, "Load a sample or a folder",               [this] { onLoad    (); });
    filePane    .addButton(ArsNovaUI::IconLibrary::get().reload, "Analyse again with the current settings", [this] { onAnalyse (); });
    settingsPane.addButton(ArsNovaUI::IconLibrary::get().settings, "Settings",                              [this] { onSettings(); });

    filePane    .look = ArsNovaUI::ButtonPane::Look::Flat;
    settingsPane.look = ArsNovaUI::ButtonPane::Look::Flat;

    statusLabel.setJustificationType(juce::Justification::centredLeft);

    addAndMakeVisible(filePane);
    addAndMakeVisible(patchControls);
    addAndMakeVisible(settingsPane);
    addAndMakeVisible(statusLabel);
}

void CorpusBar::resized()
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    juce::Rectangle<int> bounds = getContentBounds();

    const int paneWidth     = filePane.idealWidth(bounds.getHeight());
    const int settingsWidth = settingsPane.idealWidth(bounds.getHeight());
    const int patchWidth    = patchControls.idealWidth(bounds.getHeight());

    statusLabel.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight));
    statusLabel.setColour(juce::Label::textColourId, lookAndFeel.softTextColour);

    filePane.setBounds(bounds.removeFromLeft(paneWidth));
    bounds.removeFromLeft(contentSpacing);

    juce::Rectangle<int> settingsSlot = bounds.withRight(getWidth() - ArsNovaUI::Theme::windowGutter);

    settingsSlot = settingsSlot.withLeft(settingsSlot.getRight() - settingsWidth);

    if (retractedSettingsColumn.has_value()) {
        settingsSlot = settingsSlot.withCentre({ (retractedSettingsColumn->getStart() + retractedSettingsColumn->getEnd()) / 2, bounds.getCentreY() });
    }

    settingsPane.setBounds(settingsSlot);

    const int patchRight = settingsSlot.getX() - contentSpacing;

    patchControls.setBounds(bounds.withRight(patchRight).withLeft(patchRight - patchWidth));

    statusLabel.setBounds(bounds.withRight(patchControls.getX() - contentSpacing));

    dividerPositions = { filePane.getRight() + contentSpacing / 2, patchControls.getX() - contentSpacing / 2, settingsPane.getX() - contentSpacing / 2 };

    repaint();
}

void CorpusBar::paintOverBar(juce::Graphics& graphics)
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const float dividerHeight = getHeight() * dividerHeightRatio;
    const float dividerTop    = (getHeight() - dividerHeight) * 0.5f;

    graphics.setColour(lookAndFeel.borderStrongColour);

    for (const int dividerX : dividerPositions) {
        graphics.fillRect(juce::Rectangle<float>(static_cast<float>(dividerX), dividerTop, ArsNovaUI::Theme::borderThickness, dividerHeight));
    }
}
