#include "Editor/MappingSession.h"

#include <ArsNovaUI/PianoKeyboard.h>

MappingSession::MappingSession(NoteMappings& noteMappings, juce::UndoManager& undoManager)
    : noteMappings(noteMappings),
      undoManager (undoManager)
{
}

MappingSession::Result MappingSession::sliceSelected(int sliceIndex)
{
    if (! isSlice(sliceIndex)) {
        return {};
    }

    slice = sliceIndex;

    if (key >= 0) {
        return map(key, sliceIndex);
    }

    key = noteMappings.firstNoteFor(sliceIndex);

    return { .outcome = Outcome::SliceSelected, .note = key, .slice = sliceIndex };
}

MappingSession::Result MappingSession::keyPressed(int noteNumber, bool dragged)
{
    if (! isNote(noteNumber)) {
        return {};
    }

    const int mappedSlice = noteMappings.sliceFor(noteNumber);
    const int playable    = isSlice(mappedSlice) ? mappedSlice : -1;

    if (dragged) {
        return { .outcome = playable >= 0 ? Outcome::Played : Outcome::None, .note = noteNumber, .slice = playable, .playSlice = playable, .flashSlice = playable };
    }

    if (slice >= 0 && key != noteNumber) {
        Result result = map(noteNumber, slice);

        result.playSlice = slice;

        return result;
    }

    key = noteNumber;

    if (playable >= 0) {
        slice = playable;

        return { .outcome = Outcome::Showing, .note = noteNumber, .slice = playable, .playSlice = playable, .flashSlice = playable };
    }

    return { .outcome = Outcome::KeySelected, .note = noteNumber };
}

MappingSession::Result MappingSession::keyRightClicked(int noteNumber)
{
    if (! isNote(noteNumber) || noteMappings.sliceFor(noteNumber) < 0) {
        return {};
    }

    undoManager.beginNewTransaction("Unmap " + ArsNovaUI::PianoKeyboard::getNoteName(noteNumber));

    noteMappings.unmapNote(noteNumber);

    return { .outcome = Outcome::UnmappedNote, .note = noteNumber };
}

MappingSession::Result MappingSession::noteReceived(int noteNumber)
{
    if (! isNote(noteNumber)) {
        return {};
    }

    const int mappedSlice = noteMappings.sliceFor(noteNumber);

    if (noteMappings.isLearnEnabled() && slice >= 0 && mappedSlice != slice && key < 0) {
        return map(noteNumber, slice);
    }

    if (isSlice(mappedSlice)) {
        key   = noteNumber;
        slice = mappedSlice;

        return { .outcome = Outcome::Showing, .note = noteNumber, .slice = mappedSlice };
    }

    return {};
}

MappingSession::Result MappingSession::unmapSelection()
{
    if (key >= 0 && noteMappings.sliceFor(key) >= 0) {
        return keyRightClicked(key);
    }

    if (key < 0 && slice >= 0 && noteMappings.firstNoteFor(slice) >= 0) {
        undoManager.beginNewTransaction("Unmap " + sampleName(slice));

        noteMappings.unmapSlice(slice);

        return { .outcome = Outcome::UnmappedSlice, .slice = slice };
    }

    return {};
}

MappingSession::Result MappingSession::clearAll()
{
    undoManager.beginNewTransaction("Clear all MIDI mappings");

    noteMappings.clear();

    key   = -1;
    slice = -1;

    return { .outcome = Outcome::Cleared };
}

void MappingSession::corpusChanged(int newSliceCount)
{
    sliceCount = std::max(0, newSliceCount);
    slice      = -1;
}

bool MappingSession::canUnmap() const
{
    if (key >= 0) {
        return noteMappings.sliceFor(key) >= 0;
    }

    return slice >= 0 && noteMappings.firstNoteFor(slice) >= 0;
}

juce::String MappingSession::describe(const Result& result)
{
    const juce::String noteName = result.note >= 0 ? ArsNovaUI::PianoKeyboard::getNoteName(result.note) : juce::String();

    switch (result.outcome) {
        case Outcome::Mapped:
            return "Mapped " + noteName + " to " + sampleName(result.slice);
        case Outcome::Played:
        case Outcome::Showing:
            return noteName + " plays " + sampleName(result.slice);
        case Outcome::KeySelected:
            return noteName + " selected. Click a sample on the map to map it.";
        case Outcome::SliceSelected:
            return result.note >= 0 ? sampleName(result.slice) + " (mapped to " + noteName + ")" : sampleName(result.slice) + " selected. Press a key to map it.";
        case Outcome::UnmappedNote:
            return "Unmapped " + noteName;
        case Outcome::UnmappedSlice:
            return "Unmapped " + sampleName(result.slice);
        case Outcome::Cleared:
            return "All MIDI mappings cleared";
        case Outcome::None:
            break;
    }

    return {};
}

juce::String MappingSession::sampleName(int sliceIndex)
{
    return "Sample #" + juce::String(static_cast<juce::int64>(sliceIndex) + 1);
}

MappingSession::Result MappingSession::map(int noteNumber, int sliceIndex)
{
    if (! isNote(noteNumber) || ! isSlice(sliceIndex)) {
        return {};
    }

    undoManager.beginNewTransaction("Map " + ArsNovaUI::PianoKeyboard::getNoteName(noteNumber));

    noteMappings.map(noteNumber, sliceIndex);

    key   = noteNumber;
    slice = sliceIndex;

    return { .outcome = Outcome::Mapped, .note = noteNumber, .slice = sliceIndex };
}
