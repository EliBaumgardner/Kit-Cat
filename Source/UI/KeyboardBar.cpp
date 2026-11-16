#include "UI/KeyboardBar.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Theme/IconLibrary.h>

KeyboardBar::KeyboardBar()
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio),
      unmapButton   (actionsPane.addButton("Unmap the selected note or sample"))
{
    ArsNovaUI::IconButton& clearButton = actionsPane.addButton("Clear all MIDI note mappings", [this] { onClearAllClicked(); });

    octavePane.addButton(ArsNovaUI::IconLibrary::get().chevronLeft, "Shift keyboard one octave down", [this] {
        pianoKeyboard.shiftOctave(-1);

        showRange();
    });

    octavePane.addButton(ArsNovaUI::IconLibrary::get().chevronRight, "Shift keyboard one octave up", [this] {
        pianoKeyboard.shiftOctave(1);

        showRange();
    });

    unmapButton.setText("Unmap");
    clearButton.setText("Clear all");

    statusLabel.setText("Click a sample or key to map", juce::dontSendNotification);
    statusLabel.setJustificationType(juce::Justification::centredLeft);

    unmapButton.setEnabled(false);

    unmapButton.onClick = [this] { onUnmapClicked(); };

    rangeLabel.setJustificationType(juce::Justification::centred);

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
    const juce::String lowestName  = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.lowestNote);
    const juce::String highestName = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.highestNote);
    const juce::String rangeText   = lowestName + " - " + highestName;

    rangeLabel.setText(rangeText, juce::dontSendNotification);
}
