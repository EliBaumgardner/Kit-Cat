module KitCat.Editor;

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import std;

CorpusBar::CorpusBar(KitCatAudioProcessor& processor)
    : KitUI::Bar   (Orientation::Horizontal, KitUI::Theme::contentInsetRatio),
      patchControls(processor, processor.patchFiles.patch, processor.patchFiles.patchFolder)
{
    filePane    .addButton(KitUI::IconLibrary::get().import, "Load a sample or a folder",                   [this] { onLoad    (); });
    filePane    .addButton(KitUI::IconLibrary::get().reload, "Analyse again with the current settings", [this] { onAnalyse (); });
    settingsPane.addButton(KitUI::IconLibrary::get().settings, "Settings",                                  [this] { onSettings(); });

    filePane    .look = KitUI::ButtonPane::Look::Flat;
    settingsPane.look = KitUI::ButtonPane::Look::Flat;

    statusLabel.setJustificationType(juce::Justification::centredLeft);

    addAndMakeVisible(filePane);
    addAndMakeVisible(patchControls);
    addAndMakeVisible(settingsPane);
    addAndMakeVisible(statusLabel);
}

void CorpusBar::resized()
{
    const KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    juce::Rectangle<int> bounds = getContentBounds();

    const int paneWidth     = filePane.idealWidth(bounds.getHeight());
    const int settingsWidth = settingsPane.idealWidth(bounds.getHeight());
    const int patchWidth    = patchControls.idealWidth(bounds.getHeight());

    statusLabel.setFont(lookAndFeel.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::textHeight));
    statusLabel.setColour(juce::Label::textColourId, lookAndFeel.softTextColour);

    filePane.setBounds(bounds.removeFromLeft(paneWidth));
    bounds.removeFromLeft(contentSpacing);

    patchControls.setBounds(bounds.removeFromLeft(patchWidth));
    bounds.removeFromLeft(contentSpacing);

    juce::Rectangle<int> settingsSlot = bounds.withRight(getWidth() - KitUI::Theme::windowGutter);

    settingsSlot = settingsSlot.withLeft(settingsSlot.getRight() - settingsWidth);

    if (retractedSettingsColumn.has_value()) {
        settingsSlot = settingsSlot.withCentre({ (retractedSettingsColumn->getStart() + retractedSettingsColumn->getEnd()) / 2, bounds.getCentreY() });
    }

    settingsPane.setBounds(settingsSlot);

    statusLabel.setBounds(bounds.withRight(settingsSlot.getX() - contentSpacing));

    dividerPositions = { filePane.getRight() + contentSpacing / 2, patchControls.getRight() + contentSpacing / 2, settingsPane.getX() - contentSpacing / 2 };

    repaint();
}

void CorpusBar::paintOverBar(juce::Graphics& graphics)
{
    const KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const float dividerHeight = getHeight() * dividerHeightRatio;
    const float dividerTop    = (getHeight() - dividerHeight) * 0.5f;

    graphics.setColour(lookAndFeel.borderStrongColour);

    for (const int dividerX : dividerPositions) {
        graphics.fillRect(juce::Rectangle<float>(static_cast<float>(dividerX), dividerTop, KitUI::Theme::borderThickness, dividerHeight));
    }
}
