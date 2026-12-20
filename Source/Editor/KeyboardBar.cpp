module KitCat.Editor;

import "Libraries/JuceInterface.h";
import std;

KeyboardBar::KeyboardBar()
    : ArsNovaUI::Bar(Orientation::Horizontal, ArsNovaUI::Theme::contentInsetRatio)
{
    configureButtons();

    configureKeyboard();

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

    juce::Rectangle<int> bounds  = getLocalBounds().reduced(contentInset);
    juce::Rectangle<int> toolbar = bounds.removeFromTop(ArsNovaUI::Theme::barHeight);

    const int octaveWidth = octavePane.idealWidth(toolbar.getHeight());
    const int halfSpacing = contentSpacing / 2;

    const juce::Font statusFont = lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight);
    const juce::Font rangeFont  = lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Mono, ArsNovaUI::Theme::textHeight);

    bounds.removeFromTop(toolbarGap);

    statusLabel.setFont(statusFont);
    statusLabel.setColour(juce::Label::textColourId, lookAndFeel.softTextColour);

    rangeLabel.setFont(rangeFont);
    rangeLabel.setColour(juce::Label::textColourId, lookAndFeel.mutedTextColour);

    octavePane.setBounds(toolbar.removeFromLeft(octaveWidth));
    actionsPane.setBounds(toolbar.removeFromRight(actionsPaneWidth));

    toolbar.removeFromLeft(halfSpacing);
    toolbar.removeFromRight(contentSpacing);

    rangeLabel.setBounds(toolbar.removeFromLeft(rangeLabelWidth));

    toolbar.removeFromLeft(contentSpacing);

    statusLabel.setBounds(toolbar);
    pianoKeyboard.setBounds(bounds);

    dividerPositions = { rangeLabel.getRight() + contentSpacing / 2, actionsPane.getX() - contentSpacing / 2 };

    repaint();
}

void KeyboardBar::paintOverBar(juce::Graphics& graphics)
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const juce::Rectangle<int> toolbar = getLocalBounds().reduced(contentInset).removeFromTop(ArsNovaUI::Theme::barHeight);

    const float dividerHeight = toolbar.getHeight() * dividerHeightRatio;
    const float dividerTop    = toolbar.getY() + (toolbar.getHeight() - dividerHeight) * 0.5f;

    graphics.setColour(lookAndFeel.borderStrongColour);

    for (const int dividerX : dividerPositions) {
        graphics.fillRect(juce::Rectangle<float>(static_cast<float>(dividerX), dividerTop, ArsNovaUI::Theme::borderThickness, dividerHeight));
    }
}

void KeyboardBar::showSelection(int noteNumber)
{
    if (noteNumber >= 0) {
        pianoKeyboard.setSelectedKey(noteNumber);
    } else {
        pianoKeyboard.clearSelection();
    }
}

void KeyboardBar::configureButtons()
{
    const ArsNovaUI::IconLibrary& icons = ArsNovaUI::IconLibrary::get();

    learnButton = &actionsPane.addButton("Map a MIDI note to the selected sample when it is played", [this] {
        if (onLearnClicked != nullptr) {
            onLearnClicked();
        }
    });

    unmapButton = &actionsPane.addButton("Unmap the selected note or sample", [this] {
        if (onUnmapClicked != nullptr) {
            onUnmapClicked();
        }
    });

    ArsNovaUI::IconButton& clearButton = actionsPane.addButton("Clear all MIDI note mappings", [this] {
        if (onClearAllClicked != nullptr) {
            onClearAllClicked();
        }
    });

    octaveDownButton = &octavePane.addButton(icons.chevronLeft, "Shift keyboard one octave down", [this] { shiftOctave(-1); });
    octaveUpButton   = &octavePane.addButton(icons.chevronRight, "Shift keyboard one octave up", [this] { shiftOctave(1); });

    learnButton->setText("Learn");
    unmapButton->setText("Unmap");
    clearButton.setText("Clear all");

    learnButton->setTitle("MIDI learn");
    unmapButton->setTitle("Unmap");
    clearButton.setTitle("Clear all mappings");
    octaveDownButton->setTitle("Octave down");
    octaveUpButton->setTitle("Octave up");

    actionsPane.look = ArsNovaUI::ButtonPane::Look::Flat;
    octavePane .look = ArsNovaUI::ButtonPane::Look::Flat;

    unmapButton->setEnabled(false);
}

void KeyboardBar::configureKeyboard()
{
    pianoKeyboard.setTitle("Keyboard");
    pianoKeyboard.setDescription("Click a key to select it, map it to the selected sample or play its sample. Right-click a key to unmap it.");

    statusLabel.setTitle("Mapping status");
    statusLabel.setText("Click a sample or key to map", juce::dontSendNotification);
    statusLabel.setJustificationType(juce::Justification::centredLeft);

    rangeLabel.setJustificationType(juce::Justification::centred);

    pianoKeyboard.onNoteClicked = [this](int noteNumber) {
        KeyGesture gesture = KeyGesture::Pressed;

        if (pressTracker.pressInProgress) {
            gesture = KeyGesture::Dragged;
        }

        if (onKeyPressed != nullptr) {
            onKeyPressed(noteNumber, gesture);
        }
    };

    pianoKeyboard.onNoteRightClicked = [this](int noteNumber) {
        if (onKeyRightClicked != nullptr) {
            onKeyRightClicked(noteNumber);
        }
    };

    pianoKeyboard.addMouseListener(&pressTracker, false);
}

void KeyboardBar::showRange()
{
    const juce::String lowestName  = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.lowestNote);
    const juce::String highestName = ArsNovaUI::PianoKeyboard::getNoteName(pianoKeyboard.highestNote);
    const juce::String range       = lowestName + " - " + highestName;

    const int lowestBelow  = pianoKeyboard.lowestNote - ArsNovaUI::PianoKeyboard::notesPerOctave;
    const int highestAbove = pianoKeyboard.highestNote + ArsNovaUI::PianoKeyboard::notesPerOctave;

    const bool octaveBelowFits = lowestBelow >= 0;
    const bool octaveAboveFits = highestAbove <= ArsNovaUI::PianoKeyboard::highestMidiNote;

    rangeLabel.setText(range, juce::dontSendNotification);

    octaveDownButton->setEnabled(octaveBelowFits);
    octaveUpButton->setEnabled(octaveAboveFits);
}

void KeyboardBar::shiftOctave(int direction)
{
    const int shift = direction * ArsNovaUI::PianoKeyboard::notesPerOctave;

    const int shiftedLowest  = pianoKeyboard.lowestNote + shift;
    const int shiftedHighest = pianoKeyboard.highestNote + shift;

    const bool wholeOctaveFits = shiftedLowest >= 0 && shiftedHighest <= ArsNovaUI::PianoKeyboard::highestMidiNote;

    if (wholeOctaveFits) {
        pianoKeyboard.shiftOctave(direction);
    }

    showRange();
}

void KeyboardBar::PressTracker::mouseDown(const juce::MouseEvent& event)
{
    juce::ignoreUnused(event);

    pressInProgress = true;
}

void KeyboardBar::PressTracker::mouseUp(const juce::MouseEvent& event)
{
    juce::ignoreUnused(event);

    pressInProgress = false;
}
