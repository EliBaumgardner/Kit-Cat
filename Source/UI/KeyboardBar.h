#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/PianoKeyboard.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

/*
    The keyboard bar along the bottom of the map: an on-screen piano visualizer and MIDI note mapping
    controller. It holds octave shifting controls (◀, ▶, and note range display), a status prompt
    explaining the current mapping state or action, action buttons to unmap or clear mappings, and the
    ArsNovaUI::PianoKeyboard component displaying mapped samples, active note presses, and selections.

    KitCatAudioProcessorEditor wires it to CorpusMap and KitCatAudioProcessor so that selecting a
    sample and pressing a key (or pressing a key and selecting a sample) establishes a mapping, and
    incoming/clicked MIDI notes trigger the mapped slices while visualizing the keys.
*/

class KeyboardBar : public ArsNovaUI::Bar
{
public:
    KeyboardBar();

    void resized () override;

    void setPrompt       (const juce::String& text);
    void setSelectedKey  (int noteNumber);
    int  getSelectedKey  () const;
    void clearSelection  ();

    void setKeyMapped    (int noteNumber, bool mapped, juce::Colour markerColour = juce::Colour());
    bool isKeyMapped     (int noteNumber) const;
    void clearAllMappings();

    void setKeyPressed   (int noteNumber, bool pressed);
    void setUnmapEnabled (bool enabled);

    void updateRangeLabel();

    std::function<void(int noteNumber)> onNoteClicked;
    std::function<void(int noteNumber)> onNoteRightClicked;
    std::function<void()> onUnmapClicked;
    std::function<void()> onClearAllClicked;

    ArsNovaUI::PianoKeyboard pianoKeyboard;

    static constexpr int defaultHeight = 94;

private:
    ArsNovaUI::ButtonPane octavePane;
    ArsNovaUI::ButtonPane actionsPane;

    ArsNovaUI::IconButton* unmapButton = nullptr;
    ArsNovaUI::IconButton* clearButton = nullptr;

    juce::Label rangeLabel;
    juce::Label statusLabel;
};
