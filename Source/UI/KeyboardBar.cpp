#include "UI/KeyboardBar.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Theme/IconLibrary.h>

KeyboardBar::KeyboardBar()
    : ArsNovaUI::Bar  (Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio),
      learnButton     (actionsPane.addButton("Map a MIDI note to the selected sample when it is played", [this] { if (onLearnClicked != nullptr) onLearnClicked(); })),
      unmapButton     (actionsPane.addButton("Unmap the selected note or sample", [this] { if (onUnmapClicked != nullptr) onUnmapClicked(); })),
      octaveDownButton(octavePane.addButton(ArsNovaUI::IconLibrary::get().chevronLeft, "Shift keyboard one octave down", [this] { shiftOctave(-1); })),
      octaveUpButton  (octavePane.addButton(ArsNovaUI::IconLibrary::get().chevronRight, "Shift keyboard one octave up", [this] { shiftOctave(1); }))
{
    ArsNovaUI::IconButton& clearButton = actionsPane.addButton("Clear all MIDI note mappings", [this] { if (onClearAllClicked != nullptr) onClearAllClicked(); });

    learnButton.setText("Learn");
    unmapButton.setText("Unmap");
    clearButton.setText("Clear all");

    learnButton.setTitle("MIDI learn");
    unmapButton.setTitle("Unmap");
    clearButton.setTitle("Clear all mappings");
    octaveDownButton.setTitle("Octave down");
    octaveUpButton.setTitle("Octave up");
    pianoKeyboard.setTitle("Keyboard");
    pianoKeyboard.setDescription("Click a key to select it, map it to the selected sample or play its sample. Right-click a key to unmap it.");
    statusLabel.setTitle("Mapping status");

    statusLabel.setText("Click a sample or key to map", juce::dontSendNotification);
    statusLabel.setJustificationType(juce::Justification::centredLeft);
    rangeLabel.setJustificationType(juce::Justification::centred);

    unmapButton.setEnabled(false);

    pianoKeyboard.onNoteClicked      = [this](int noteNumber) { if (onKeyPressed != nullptr) onKeyPressed(noteNumber, pressTracker.pressInProgress); };
    pianoKeyboard.onNoteRightClicked = [this](int noteNumber) { if (onKeyRightClicked != nullptr) onKeyRightClicked(noteNumber); };

    pianoKeyboard.addMouseListener(&pressTracker, false);

    addAndMakeVisible(octavePane);
    addAndMakeVisible(rangeLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(actionsPane);
    addAndMakeVisible(pianoKeyboard);

    showRange();
}

KeyboardBar::~KeyboardBar()
{
    pianoKeyboard.removeMouseListener(&pressTracker);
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

void KeyboardBar::showSelection(int noteNumber)
{
    if (noteNumber >= 0) {
        pianoKeyboard.setSelectedKey(noteNumber);
    } else {
        pianoKeyboard.clearSelection();
    }
}

void KeyboardBar::showMappedKey(int noteNumber, juce::Colour colour)
{
    pianoKeyboard.setKeyMapped(noteNumber, true, colour);
}

void KeyboardBar::showNotePressed(int noteNumber, bool pressed)
{
    pianoKeyboard.setKeyPressed(noteNumber, pressed);
}

void KeyboardBar::releaseAllNotes()
{
    pianoKeyboard.clearAllPressedKeys();
}

void KeyboardBar::clearMappedKeys()
{
    pianoKeyboard.clearAllMappings();
}

void KeyboardBar::setStatus(const juce::String& text)
{
    statusLabel.setText(text, juce::dontSendNotification);
}

void KeyboardBar::setUnmapEnabled(bool enabled)
{
    unmapButton.setEnabled(enabled);
}

void KeyboardBar::setLearnShown(bool enabled)
{
    learnButton.setSelected(enabled);
}

void KeyboardBar::showRange()
{
    const juce::String lowestName  = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.lowestNote);
    const juce::String highestName = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.highestNote);

    rangeLabel.setText(lowestName + " - " + highestName, juce::dontSendNotification);

    octaveDownButton.setEnabled(pianoKeyboard.lowestNote - ArsNovaUI::PianoKeyboard::notesPerOctave >= 0);
    octaveUpButton.setEnabled(pianoKeyboard.highestNote + ArsNovaUI::PianoKeyboard::notesPerOctave <= ArsNovaUI::PianoKeyboard::highestMidiNote);
}

void KeyboardBar::shiftOctave(int direction)
{
    const int shift = direction * ArsNovaUI::PianoKeyboard::notesPerOctave;

    // Only a whole octave: PianoKeyboard would otherwise stop part-way at the end of MIDI's range.
    if (pianoKeyboard.lowestNote + shift >= 0 && pianoKeyboard.highestNote + shift <= ArsNovaUI::PianoKeyboard::highestMidiNote) {
        pianoKeyboard.shiftOctave(direction);
    }

    showRange();
}
