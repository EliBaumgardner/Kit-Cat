module KitCat.Editor;

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import std;

MappingSession::MappingSession(NoteMappings& noteMappings, juce::UndoManager& undoManager)
    : noteMappings(noteMappings),
      undoManager (undoManager)
{
}

MappingSession::Result MappingSession::sliceSelected(int sliceIndex)
{
    if (sliceIndex < 0 || sliceIndex >= sliceCount) {
        return {};
    }

    selectedSlice = sliceIndex;

    if (selectedKey >= 0) {
        return map(selectedKey, sliceIndex);
    }

    selectedKey = noteMappings.firstNoteFor(sliceIndex);

    return { .outcome = Outcome::SliceSelected, .note = selectedKey, .slice = sliceIndex };
}

MappingSession::Result MappingSession::keyPressed(int noteNumber, KeyboardBar::KeyGesture gesture)
{
    const int mappedSlice = noteMappings.sliceFor(noteNumber);

    const bool isNote          = noteNumber >= 0 && noteNumber < NoteMappings::noteCount;
    const bool playsSlice      = mappedSlice >= 0 && mappedSlice < sliceCount;
    const bool mapsToSelection = selectedSlice >= 0 && selectedKey != noteNumber;

    if (! isNote) {
        return {};
    }

    if (gesture == KeyboardBar::KeyGesture::Dragged && playsSlice) {
        return { .outcome = Outcome::Played, .note = noteNumber, .slice = mappedSlice, .playSlice = mappedSlice, .flashSlice = mappedSlice };
    }

    if (gesture == KeyboardBar::KeyGesture::Dragged) {
        return { .note = noteNumber };
    }

    if (mapsToSelection) {
        Result result = map(noteNumber, selectedSlice);

        result.playSlice = selectedSlice;

        return result;
    }

    selectedKey = noteNumber;

    if (playsSlice) {
        selectedSlice = mappedSlice;

        return { .outcome = Outcome::Showing, .note = noteNumber, .slice = mappedSlice, .playSlice = mappedSlice, .flashSlice = mappedSlice };
    }

    return { .outcome = Outcome::KeySelected, .note = noteNumber };
}

MappingSession::Result MappingSession::keyRightClicked(int noteNumber)
{
    const bool isNote = noteNumber >= 0 && noteNumber < NoteMappings::noteCount;

    if (! isNote || noteMappings.sliceFor(noteNumber) < 0) {
        return {};
    }

    undoManager.beginNewTransaction("Unmap " + ArsNovaUI::PianoKeyboard::getNoteName(noteNumber));

    noteMappings.unmapNote(noteNumber);

    return { .outcome = Outcome::UnmappedNote, .note = noteNumber };
}

MappingSession::Result MappingSession::noteReceived(int noteNumber)
{
    const int mappedSlice = noteMappings.sliceFor(noteNumber);

    const bool isNote     = noteNumber >= 0 && noteNumber < NoteMappings::noteCount;
    const bool playsSlice = mappedSlice >= 0 && mappedSlice < sliceCount;
    const bool learns     = noteMappings.isLearnEnabled() && selectedSlice >= 0 && mappedSlice != selectedSlice && selectedKey < 0;

    if (! isNote) {
        return {};
    }

    if (learns) {
        return map(noteNumber, selectedSlice);
    }

    if (playsSlice) {
        selectedKey   = noteNumber;
        selectedSlice = mappedSlice;

        return { .outcome = Outcome::Showing, .note = noteNumber, .slice = mappedSlice };
    }

    return {};
}

MappingSession::Result MappingSession::unmapSelection()
{
    const juce::String sampleName = "Sample #" + juce::String(static_cast<juce::int64>(selectedSlice) + 1);

    if (selectedKey >= 0 && noteMappings.sliceFor(selectedKey) >= 0) {
        return keyRightClicked(selectedKey);
    }

    if (selectedKey < 0 && selectedSlice >= 0 && noteMappings.firstNoteFor(selectedSlice) >= 0) {
        undoManager.beginNewTransaction("Unmap " + sampleName);

        noteMappings.unmapSlice(selectedSlice);

        return { .outcome = Outcome::UnmappedSlice, .slice = selectedSlice };
    }

    return {};
}

MappingSession::Result MappingSession::clearAll()
{
    undoManager.beginNewTransaction("Clear all MIDI mappings");

    noteMappings.clear();

    selectedKey   = -1;
    selectedSlice = -1;

    return { .outcome = Outcome::Cleared };
}

void MappingSession::corpusChanged(int newSliceCount)
{
    sliceCount    = std::max(0, newSliceCount);
    selectedSlice = -1;
}

bool MappingSession::canUnmap() const
{
    if (selectedKey >= 0) {
        return noteMappings.sliceFor(selectedKey) >= 0;
    }

    return selectedSlice >= 0 && noteMappings.firstNoteFor(selectedSlice) >= 0;
}

juce::String MappingSession::describe(const Result& result)
{
    const juce::String sampleName = "Sample #" + juce::String(static_cast<juce::int64>(result.slice) + 1);

    juce::String noteName;

    if (result.note >= 0) {
        noteName = ArsNovaUI::PianoKeyboard::getNoteName(result.note);
    }

    switch (result.outcome) {
        case Outcome::Mapped:        return "Mapped " + noteName + " to " + sampleName;
        case Outcome::Played:        return noteName + " plays " + sampleName;
        case Outcome::Showing:       return noteName + " plays " + sampleName;
        case Outcome::KeySelected:   return noteName + " selected. Click a sample on the map to map it.";
        case Outcome::UnmappedNote:  return "Unmapped " + noteName;
        case Outcome::UnmappedSlice: return "Unmapped " + sampleName;
        case Outcome::Cleared:       return "All MIDI mappings cleared";
        case Outcome::None:          return {};

        case Outcome::SliceSelected:
            break;
    }

    if (result.note >= 0) {
        return sampleName + " (mapped to " + noteName + ")";
    }

    return sampleName + " selected. Press a key to map it.";
}

MappingSession::Result MappingSession::map(int noteNumber, int sliceIndex)
{
    const bool isNote  = noteNumber >= 0 && noteNumber < NoteMappings::noteCount;
    const bool isSlice = sliceIndex >= 0 && sliceIndex < sliceCount;

    if (! isNote || ! isSlice) {
        return {};
    }

    undoManager.beginNewTransaction("Map " + ArsNovaUI::PianoKeyboard::getNoteName(noteNumber));

    noteMappings.map(noteNumber, sliceIndex);

    selectedKey   = noteNumber;
    selectedSlice = sliceIndex;

    return { .outcome = Outcome::Mapped, .note = noteNumber, .slice = sliceIndex };
}
