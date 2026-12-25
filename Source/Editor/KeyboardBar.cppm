export module KitCat.Editor:KeyboardBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    KeyboardBar shows which MIDI keys have sounds assigned and lets the user play them on screen. It
    distinguishes the first press from keys crossed during a drag, so MappingSession can let the
    user audition a row of sounds without reassigning each key.
*/

export class KeyboardBar : public KitUI::Bar
{
public:
    KeyboardBar();
    ~KeyboardBar() override;

    void resized () override;

    void showSelection (int noteNumber);

    enum class KeyGesture
    {
        Pressed,
        Dragged
    };

    KitUI::PianoKeyboard pianoKeyboard;

    juce::Label statusLabel;

    KitUI::IconButton* learnButton = nullptr;
    KitUI::IconButton* unmapButton = nullptr;

    std::function<void(int noteNumber, KeyGesture gesture)> onKeyPressed;
    std::function<void(int noteNumber)>                     onKeyRightClicked;

    std::function<void()> onUnmapClicked;
    std::function<void()> onClearAllClicked;
    std::function<void()> onLearnClicked;

    static constexpr int contentInset   = static_cast<int>(KitUI::Theme::barHeight * KitUI::Theme::contentInsetRatio + 0.5f);
    static constexpr int toolbarGap     = 4;
    static constexpr int keyboardHeight = 32;

    static constexpr int defaultHeight = contentInset * 2 + KitUI::Theme::barHeight + toolbarGap + keyboardHeight;

private:
    void paintOverBar (juce::Graphics& graphics) override;

    void configureButtons  ();
    void configureKeyboard ();
    void showRange         ();
    void shiftOctave       (int direction);

    struct PressTracker : public juce::MouseListener
    {
        void mouseDown (const juce::MouseEvent& event) override;
        void mouseUp   (const juce::MouseEvent& event) override;

        bool pressInProgress = false;
    };

    PressTracker pressTracker;

    juce::Label rangeLabel;

    KitUI::ButtonPane actionsPane;
    KitUI::ButtonPane octavePane;

    KitUI::IconButton* octaveDownButton = nullptr;
    KitUI::IconButton* octaveUpButton       = nullptr;

    std::array<int, 2> dividerPositions {};

    static constexpr float dividerHeightRatio = 0.6f;

    static constexpr int rangeLabelWidth  = 64;
    static constexpr int actionsPaneWidth = 210;
};
