#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/PianoKeyboard.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

/*
    The bar along the bottom of the map: a row of controls above pianoKeyboard, an
    ArsNovaUI::PianoKeyboard showing the keys. The row holds two octave buttons that shift the
    keys down or up by 12 notes with the lowest and highest note shown beside them, statusLabel in
    the space between, and actionsPane on the right with unmapButton (Unmap) and a Clear all
    button. It holds no logic of its own beyond the octave buttons: Unmap and Clear all call
    onUnmapClicked and onClearAllClicked, which KitCatAudioProcessorEditor assigns, along with the
    click callbacks of pianoKeyboard.

    NoteMapper writes statusLabel, enables unmapButton, which starts disabled, and sets which keys
    pianoKeyboard shows as selected and mapped. The editor's timerCallback shows a key as pressed
    for each MIDI note-on and releases it for each note-off.
*/

class KeyboardBar : public ArsNovaUI::Bar
{
public:
    KeyboardBar();

    void resized () override;

    std::function<void()> onUnmapClicked;
    std::function<void()> onClearAllClicked;

    ArsNovaUI::PianoKeyboard pianoKeyboard;

    juce::Label statusLabel;

    ArsNovaUI::ButtonPane actionsPane;

    ArsNovaUI::IconButton& unmapButton;

    static constexpr int defaultHeight = 94;

private:
    void showRange ();

    ArsNovaUI::ButtonPane octavePane;

    juce::Label rangeLabel;

    static constexpr int rangeLabelWidth  = 64;
    static constexpr int actionsPaneWidth = 150;
    static constexpr int toolbarGap       = 4;
};
