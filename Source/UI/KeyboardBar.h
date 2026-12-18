#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/PianoKeyboard.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

/*
    The bar along the bottom of the map: a row of controls above an ArsNovaUI::PianoKeyboard
    showing the keys. The row holds two octave buttons that shift the keys down or up by 12 notes,
    each disabled when a whole octave more does not fit in MIDI's 0 to 127, with the lowest and
    highest note shown beside them, the status text in the space between, and on the right the
    MIDI learn switch, Unmap and Clear all.

    It holds no mapping logic. A press on a key calls onKeyPressed with dragged false; a key that
    a drag across the keyboard reaches afterwards calls it with dragged true. JUCE calls a
    component's own mouse handler before its listeners, so the keyboard reports the pressed key
    before the bar's listener marks the press as begun, and every key reported while it lasts was
    reached by dragging. Right-clicking a key calls onKeyRightClicked; Unmap, Clear all and the
    learn switch call onUnmapClicked, onClearAllClicked and onLearnClicked.

    KitCatAudioProcessorEditor assigns the callbacks and shows each mapping change through
    showSelection, showMappedKey, clearMappedKeys, setStatus, setUnmapEnabled and setLearnShown.
    Its timerCallback shows a key as pressed for each MIDI note-on and releases it for each
    note-off through showNotePressed.
*/

class KeyboardBar : public ArsNovaUI::Bar
{
public:
    KeyboardBar();
    ~KeyboardBar() override;

    void resized () override;

    void showSelection   (int noteNumber);
    void showMappedKey   (int noteNumber, juce::Colour colour);
    void showNotePressed (int noteNumber, bool pressed);
    void releaseAllNotes ();
    void clearMappedKeys ();
    void setStatus       (const juce::String& text);
    void setUnmapEnabled (bool enabled);
    void setLearnShown   (bool enabled);

    [[nodiscard]] int  selectedKey     () const noexcept { return pianoKeyboard.selectedKey; }
    [[nodiscard]] bool isUnmapEnabled  () const { return unmapButton.isEnabled(); }
    [[nodiscard]] juce::String getStatus () const { return statusLabel.getText(); }

    std::function<void(int noteNumber, bool dragged)> onKeyPressed;
    std::function<void(int noteNumber)>               onKeyRightClicked;
    std::function<void()>                             onUnmapClicked;
    std::function<void()>                             onClearAllClicked;
    std::function<void()>                             onLearnClicked;

    static constexpr int defaultHeight = 94;

private:
    void showRange   ();
    void shiftOctave (int direction);

    struct PressTracker : public juce::MouseListener
    {
        void mouseDown (const juce::MouseEvent&) override { pressInProgress = true; }
        void mouseUp   (const juce::MouseEvent&) override { pressInProgress = false; }

        bool pressInProgress = false;
    };

    ArsNovaUI::PianoKeyboard pianoKeyboard;

    PressTracker pressTracker;

    juce::Label statusLabel;
    juce::Label rangeLabel;

    ArsNovaUI::ButtonPane actionsPane;
    ArsNovaUI::ButtonPane octavePane;

    ArsNovaUI::IconButton& learnButton;
    ArsNovaUI::IconButton& unmapButton;
    ArsNovaUI::IconButton& octaveDownButton;
    ArsNovaUI::IconButton& octaveUpButton;

    static constexpr int rangeLabelWidth  = 64;
    static constexpr int actionsPaneWidth = 210;
    static constexpr int toolbarGap       = 4;
};
