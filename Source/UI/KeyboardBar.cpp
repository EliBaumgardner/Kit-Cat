#include "UI/KeyboardBar.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

KeyboardBar::KeyboardBar()
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio),
      unmapButton   (actionsPane.addButton(nullptr, "Unmap the selected note or sample"))
{
    ArsNovaUI::IconButton& octaveDownButton = octavePane.addButton(nullptr, "Shift keyboard one octave down", [this] {
        pianoKeyboard.shiftOctave(-1);

        showRange();
    });

    ArsNovaUI::IconButton& octaveUpButton = octavePane.addButton(nullptr, "Shift keyboard one octave up", [this] {
        pianoKeyboard.shiftOctave(1);

        showRange();
    });

    ArsNovaUI::IconButton& clearButton = actionsPane.addButton(nullptr, "Clear all MIDI note mappings", [this] { onClearAllClicked(); });

    octaveDownButton.setText("<");
    octaveUpButton.setText(">");
    unmapButton.setText("Unmap");
    clearButton.setText("Clear all");
    statusLabel.setText("Click a sample or key to map", juce::dontSendNotification);

    unmapButton.setEnabled(false);

    unmapButton.onClick = [this] { onUnmapClicked(); };

    rangeLabel.setJustificationType(juce::Justification::centred);
    statusLabel.setJustificationType(juce::Justification::centredLeft);

    addAndMakeVisible(octavePane);
    addAndMakeVisible(rangeLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(actionsPane);
    addAndMakeVisible(pianoKeyboard);

    showRange();
}

void KeyboardBar::resized()
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    juce::Rectangle<int> bounds  = getContentBounds();
    juce::Rectangle<int> toolbar = bounds.removeFromTop(ArsNovaUI::Theme::barHeight);

    const int octaveWidth = octavePane.idealWidth(toolbar.getHeight());
    const int halfSpacing = contentSpacing / 2;

    bounds.removeFromTop(toolbarGap);

    statusLabel.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight));
    rangeLabel.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Mono, ArsNovaUI::Theme::textHeight));

    statusLabel.setColour(juce::Label::textColourId, lookAndFeel.softTextColour);
    rangeLabel.setColour(juce::Label::textColourId, lookAndFeel.mutedTextColour);

    octavePane.setBounds(toolbar.removeFromLeft(octaveWidth));
    actionsPane.setBounds(toolbar.removeFromRight(actionsPaneWidth));

    toolbar.removeFromLeft(halfSpacing);
    toolbar.removeFromRight(contentSpacing);

    rangeLabel.setBounds(toolbar.removeFromLeft(rangeLabelWidth));

    toolbar.removeFromLeft(contentSpacing);

    statusLabel.setBounds(toolbar);
    pianoKeyboard.setBounds(bounds);
}

void KeyboardBar::showRange()
{
    const juce::String lowestName  = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.getLowestNote());
    const juce::String highestName = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.getHighestNote());
    const juce::String rangeText   = lowestName + " - " + highestName;

    rangeLabel.setText(rangeText, juce::dontSendNotification);
}
