#include "Editor/CorpusBar.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Theme/IconLibrary.h>

CorpusBar::CorpusBar()
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio)
{
    ArsNovaUI::IconButton& saveButton = analysisPane.addButton("Save the slices and the map to a file", [this] { onSaveAnalysis(); });
    ArsNovaUI::IconButton& loadButton = analysisPane.addButton("Load slices and a map saved before",    [this] { onLoadAnalysis(); });

    saveButton.setText("Save analysis");
    loadButton.setText("Load analysis");

    filePane    .addButton(ArsNovaUI::IconLibrary::get().import, "Load a sample or a folder",               [this] { onLoad    (); });
    filePane    .addButton(ArsNovaUI::IconLibrary::get().reload, "Analyse again with the current settings", [this] { onAnalyse (); });
    settingsPane.addButton(ArsNovaUI::IconLibrary::get().settings, "Settings",                              [this] { onSettings(); });

    statusLabel.setJustificationType(juce::Justification::centredLeft);

    addAndMakeVisible(filePane);
    addAndMakeVisible(analysisPane);
    addAndMakeVisible(settingsPane);
    addAndMakeVisible(statusLabel);
}

void CorpusBar::resized()
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    juce::Rectangle<int> bounds = getContentBounds();

    const int paneWidth     = filePane.idealWidth(bounds.getHeight());
    const int settingsWidth = settingsPane.idealWidth(bounds.getHeight());
    const int analysisWidth = panelWidth - (getWidth() - bounds.getRight()) - settingsWidth - contentSpacing;

    statusLabel.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight));
    statusLabel.setColour(juce::Label::textColourId, lookAndFeel.softTextColour);

    filePane.setBounds(bounds.removeFromLeft(paneWidth));
    bounds.removeFromLeft(contentSpacing);

    settingsPane.setBounds(bounds.removeFromRight(settingsWidth));
    bounds.removeFromRight(contentSpacing);

    analysisPane.setBounds(bounds.removeFromRight(analysisWidth));
    bounds.removeFromRight(contentSpacing);

    statusLabel.setBounds(bounds);
}
