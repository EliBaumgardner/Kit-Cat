#include "Plugin/NoteMapper.h"

NoteMapper::NoteMapper(NoteMappings& noteMappings, KeyboardBar& keyboardBar, CorpusMap& corpusMap, SlicePlayer& slicePlayer)
    : noteMappings(noteMappings),
      keyboardBar (keyboardBar),
      corpusMap   (corpusMap),
      slicePlayer (slicePlayer)
{
}

void NoteMapper::sliceSelected(int sliceIndex)
{
    const int selectedKey  = keyboardBar.pianoKeyboard.getSelectedKey();
    const int mappedNote   = noteMappings.firstNoteFor(sliceIndex);
    const int sampleNumber = sliceIndex + 1;

    if (sliceIndex < 0) {
        return;
    }

    if (selectedKey >= 0) {
        mapNote(selectedKey, sliceIndex);
    } else if (mappedNote >= 0) {
        const juce::String noteName = ArsNovaUI::PianoKeyboard::getNoteName(mappedNote);
        const juce::String prompt   = "Sample #" + juce::String(sampleNumber) + " (mapped to " + noteName + ")";

        keyboardBar.pianoKeyboard.setSelectedKey(mappedNote);

        keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

        keyboardBar.unmapButton.setEnabled(true);
    } else {
        const juce::String prompt = "Sample #" + juce::String(sampleNumber) + " selected. Press a key to map it.";

        keyboardBar.pianoKeyboard.clearSelection();

        keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

        keyboardBar.unmapButton.setEnabled(false);
    }
}

void NoteMapper::keyClicked(int noteNumber)
{
    const size_t noteIndex = static_cast<size_t>(noteNumber);

    const int selectedSlice = corpusMap.selectedSlice;
    const int selectedKey   = keyboardBar.pianoKeyboard.getSelectedKey();
    const int mappedSlice   = noteMappings.slices[noteIndex].load(std::memory_order_relaxed);

    if (selectedSlice >= 0 && selectedKey != noteNumber) {
        mapNote(noteNumber, selectedSlice);

        slicePlayer.push({ SlicePlayer::CommandKind::Play, selectedSlice });
    } else if (mappedSlice >= 0) {
        slicePlayer.push({ SlicePlayer::CommandKind::Play, mappedSlice });

        corpusMap.flashSlice(mappedSlice);

        showMapping(noteNumber, mappedSlice);
    } else {
        const juce::String noteName = ArsNovaUI::PianoKeyboard::getNoteName(noteNumber);
        const juce::String prompt   = noteName + " selected. Click a sample on the map to map it.";

        keyboardBar.pianoKeyboard.setSelectedKey(noteNumber);

        keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

        keyboardBar.unmapButton.setEnabled(false);
    }
}

void NoteMapper::keyRightClicked(int noteNumber)
{
    const size_t noteIndex = static_cast<size_t>(noteNumber);

    const int mappedSlice = noteMappings.slices[noteIndex].load(std::memory_order_relaxed);

    if (mappedSlice >= 0) {
        unmapNote(noteNumber);
    }
}

void NoteMapper::noteReceived(int noteNumber)
{
    const size_t noteIndex = static_cast<size_t>(noteNumber);

    const int selectedSlice = corpusMap.selectedSlice;
    const int selectedKey   = keyboardBar.pianoKeyboard.getSelectedKey();
    const int mappedSlice   = noteMappings.slices[noteIndex].load(std::memory_order_relaxed);

    if (selectedSlice >= 0 && mappedSlice != selectedSlice && selectedKey < 0) {
        mapNote(noteNumber, selectedSlice);
    } else if (mappedSlice >= 0) {
        showMapping(noteNumber, mappedSlice);
    }
}

void NoteMapper::unmapSelection()
{
    const int selectedKey   = keyboardBar.pianoKeyboard.getSelectedKey();
    const int selectedSlice = corpusMap.selectedSlice;
    const int sampleNumber  = selectedSlice + 1;

    if (selectedKey >= 0) {
        unmapNote(selectedKey);
    } else if (selectedSlice >= 0) {
        const juce::String prompt = "Unmapped Sample #" + juce::String(sampleNumber);

        noteMappings.unmapSlice(selectedSlice);

        keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

        keyboardBar.unmapButton.setEnabled(false);
    }
}

void NoteMapper::clearAll()
{
    noteMappings.clear();

    keyboardBar.pianoKeyboard.clearSelection();

    corpusMap.selectedSlice = -1;
    corpusMap.repaint();

    keyboardBar.statusLabel.setText("All MIDI mappings cleared", juce::dontSendNotification);

    keyboardBar.unmapButton.setEnabled(false);
}

void NoteMapper::showMappings()
{
    const int selectedKey = keyboardBar.pianoKeyboard.getSelectedKey();

    keyboardBar.pianoKeyboard.clearAllMappings();

    for (int note = 0; note < NoteMappings::noteCount; ++note) {
        const int sliceIndex = noteMappings.slices[static_cast<size_t>(note)].load(std::memory_order_relaxed);

        if (sliceIndex >= 0) {
            const juce::Colour colour = corpusMap.sliceColour(sliceIndex);

            keyboardBar.pianoKeyboard.setKeyMapped(note, true, colour);
        }
    }

    const bool selectedKeyMapped = selectedKey >= 0 && keyboardBar.pianoKeyboard.isKeyMapped(selectedKey);

    keyboardBar.unmapButton.setEnabled(selectedKeyMapped);
}

void NoteMapper::mapNote(int noteNumber, int sliceIndex)
{
    const int sampleNumber = sliceIndex + 1;

    const juce::String noteName = ArsNovaUI::PianoKeyboard::getNoteName(noteNumber);
    const juce::String prompt   = "Mapped " + noteName + " to Sample #" + juce::String(sampleNumber);

    noteMappings.map(noteNumber, sliceIndex);

    keyboardBar.pianoKeyboard.setSelectedKey(noteNumber);

    keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

    keyboardBar.unmapButton.setEnabled(true);
}

void NoteMapper::showMapping(int noteNumber, int sliceIndex)
{
    const int sampleNumber = sliceIndex + 1;

    const juce::String noteName = ArsNovaUI::PianoKeyboard::getNoteName(noteNumber);
    const juce::String prompt   = noteName + " plays Sample #" + juce::String(sampleNumber);

    corpusMap.selectedSlice = sliceIndex;
    corpusMap.repaint();

    keyboardBar.pianoKeyboard.setSelectedKey(noteNumber);

    keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

    keyboardBar.unmapButton.setEnabled(true);
}

void NoteMapper::unmapNote(int noteNumber)
{
    const juce::String noteName = ArsNovaUI::PianoKeyboard::getNoteName(noteNumber);
    const juce::String prompt   = "Unmapped " + noteName;

    noteMappings.unmapNote(noteNumber);

    keyboardBar.statusLabel.setText(prompt, juce::dontSendNotification);

    keyboardBar.unmapButton.setEnabled(false);
}
