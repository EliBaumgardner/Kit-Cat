export module KitCat.Editor:KeyboardBar;

import "Libraries/JuceInterface.h";
import std;

/*
    KeyboardBar is the bar along the bottom of the map where the user maps MIDI notes to slices. It
    holds an ArsNovaUI::PianoKeyboard, two octave buttons, a status line and the Learn, Unmap and
    Clear all buttons.

    Its button groups are drawn flat, without outlines, with a short divider between the octave
    controls, the status line and the action buttons, as in SequenceTree's bars. It keeps the top
    bar's padding, contentInset, rather than one scaled to its own height, so its height is that
    padding, a toolbar row of Theme::barHeight and keys of keyboardHeight.

    KeyboardBar holds no mapping logic. A key press calls onKeyPressed with KeyGesture::Pressed, and
    each key a drag reaches afterwards calls it with KeyGesture::Dragged. PressTracker tells the two
    apart, which relies on JUCE calling the keyboard's own mouse handler before its listeners.
    KitCatAudioProcessorEditor passes each callback to MappingSession and draws the result into the
    public pianoKeyboard, statusLabel, learnButton and unmapButton.
*/

export class KeyboardBar : public ArsNovaUI::Bar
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

    ArsNovaUI::PianoKeyboard pianoKeyboard;

    juce::Label statusLabel;

    ArsNovaUI::IconButton* learnButton = nullptr;
    ArsNovaUI::IconButton* unmapButton = nullptr;

    std::function<void(int noteNumber, KeyGesture gesture)> onKeyPressed;
    std::function<void(int noteNumber)>                     onKeyRightClicked;

    std::function<void()> onUnmapClicked;
    std::function<void()> onClearAllClicked;
    std::function<void()> onLearnClicked;

    static constexpr int contentInset   = static_cast<int>(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::contentInsetRatio + 0.5f);
    static constexpr int toolbarGap     = 4;
    static constexpr int keyboardHeight = 32;

    static constexpr int defaultHeight = contentInset * 2 + ArsNovaUI::Theme::barHeight + toolbarGap + keyboardHeight;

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

    ArsNovaUI::ButtonPane actionsPane;
    ArsNovaUI::ButtonPane octavePane;

    ArsNovaUI::IconButton* octaveDownButton = nullptr;
    ArsNovaUI::IconButton* octaveUpButton   = nullptr;

    std::array<int, 2> dividerPositions {};

    static constexpr float dividerHeightRatio = 0.6f;

    static constexpr int rangeLabelWidth  = 64;
    static constexpr int actionsPaneWidth = 210;
};
