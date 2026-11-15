#include "UI/KeyboardBar.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

KeyboardBar::KeyboardBar()
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio)
{
    ArsNovaUI::IconButton& octDown = octavePane.addButton(nullptr, "Shift keyboard one octave down", [this] {
        pianoKeyboard.shiftOctave(-1);
        updateRangeLabel();
    });
    octDown.setText("<");

    ArsNovaUI::IconButton& octUp = octavePane.addButton(nullptr, "Shift keyboard one octave up", [this] {
        pianoKeyboard.shiftOctave(1);
        updateRangeLabel();
    });
    octUp.setText(">");

    rangeLabel.setJustificationType(juce::Justification::centred);

    statusLabel.setJustificationType(juce::Justification::centredLeft);
    statusLabel.setText("Click a sample or key to map", juce::dontSendNotification);

    unmapButton = &actionsPane.addButton(nullptr, "Unmap the selected note or sample", [this] {
        if (onUnmapClicked) {
            onUnmapClicked();
        }
    });
    unmapButton->setText("Unmap");
    unmapButton->setEnabled(false);

    clearButton = &actionsPane.addButton(nullptr, "Clear all MIDI note mappings", [this] {
        if (onClearAllClicked) {
            onClearAllClicked();
        }
    });
    clearButton->setText("Clear all");

    pianoKeyboard.onNoteClicked = [this](int noteNumber) {
        if (onNoteClicked) {
            onNoteClicked(noteNumber);
        }
    };

    pianoKeyboard.onNoteRightClicked = [this](int noteNumber) {
        if (onNoteRightClicked) {
            onNoteRightClicked(noteNumber);
        }
    };

    addAndMakeVisible(octavePane);
    addAndMakeVisible(rangeLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(actionsPane);
    addAndMakeVisible(pianoKeyboard);

    updateRangeLabel();
}

void KeyboardBar::resized()
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    juce::Rectangle<int> bounds = getContentBounds();

    juce::Rectangle<int> toolbar = bounds.removeFromTop(ArsNovaUI::Theme::barHeight);
    bounds.removeFromTop(4);

    const int octaveWidth = octavePane.idealWidth(toolbar.getHeight());
    const int actionWidth = actionsPane.idealWidth(toolbar.getHeight());
    const int rangeWidth  = 64;

    statusLabel.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight));
    statusLabel.setColour(juce::Label::textColourId, lookAndFeel.softTextColour);

    rangeLabel.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Mono, ArsNovaUI::Theme::textHeight));
    rangeLabel.setColour(juce::Label::textColourId, lookAndFeel.mutedTextColour);

    octavePane.setBounds(toolbar.removeFromLeft(octaveWidth));
    toolbar.removeFromLeft(contentSpacing / 2);

    rangeLabel.setBounds(toolbar.removeFromLeft(rangeWidth));
    toolbar.removeFromLeft(contentSpacing);

    actionsPane.setBounds(toolbar.removeFromRight(actionWidth));
    toolbar.removeFromRight(contentSpacing);

    statusLabel.setBounds(toolbar);

    pianoKeyboard.setBounds(bounds);
}

void KeyboardBar::setPrompt(const juce::String& text)
{
    statusLabel.setText(text, juce::dontSendNotification);
}

void KeyboardBar::setSelectedKey(int noteNumber)
{
    pianoKeyboard.setSelectedKey(noteNumber);
    setUnmapEnabled(noteNumber >= 0 && pianoKeyboard.isKeyMapped(noteNumber));
}

int KeyboardBar::getSelectedKey() const
{
    return pianoKeyboard.getSelectedKey();
}

void KeyboardBar::clearSelection()
{
    pianoKeyboard.clearSelection();
    setUnmapEnabled(false);
}

void KeyboardBar::setKeyMapped(int noteNumber, bool mapped, juce::Colour markerColour)
{
    pianoKeyboard.setKeyMapped(noteNumber, mapped, markerColour);
    if (pianoKeyboard.getSelectedKey() == noteNumber) {
        setUnmapEnabled(mapped);
    }
}

bool KeyboardBar::isKeyMapped(int noteNumber) const
{
    return pianoKeyboard.isKeyMapped(noteNumber);
}

void KeyboardBar::clearAllMappings()
{
    pianoKeyboard.clearAllMappings();
    setUnmapEnabled(false);
}

void KeyboardBar::setKeyPressed(int noteNumber, bool pressed)
{
    pianoKeyboard.setKeyPressed(noteNumber, pressed);
}

void KeyboardBar::setUnmapEnabled(bool enabled)
{
    if (unmapButton != nullptr) {
        unmapButton->setEnabled(enabled);
    }
}

void KeyboardBar::updateRangeLabel()
{
    rangeLabel.setText(ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.getLowestNote()) + " - " +
                       ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.getHighestNote()),
                       juce::dontSendNotification);
}
