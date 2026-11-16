#pragma once

#include "Audio/SlicePlayer.h"
#include "Map/CorpusMap.h"
#include "Plugin/NoteMappings.h"
#include "UI/KeyboardBar.h"

/*
    The handler of the clicks and notes that edit NoteMappings. It keeps nothing but four
    references: it reads the key selected on KeyboardBar's piano and the slice selected on
    CorpusMap, writes NoteMappings, and shows the result in the key markers, the two selections,
    the bar's status text and whether its Unmap button is enabled.

    A key and a slice become a mapping whichever is chosen first. sliceSelected, for a press on a
    dot, maps the selected key to that slice, or with no key selected selects the key that already
    plays it. keyClicked maps the key to the selected slice and plays it, unless no slice is
    selected or the key is the selected one; then it plays the slice the key has, or selects the
    key when it has none. noteReceived, for a MIDI note-on, maps the note to the selected slice
    when no key is selected, and otherwise selects the note's key and slice; it plays nothing,
    because processBlock already has. keyRightClicked, unmapSelection and clearAll remove
    mappings, and showMappings marks each mapped key in its slice's colour.

    KitCatAudioProcessorEditor owns it, calls each function from the component callback it
    answers, and calls showMappings from NoteMappings::onChanged and when the corpus changes. It
    runs on the message thread and plays through SlicePlayer::push.
*/

class NoteMapper
{
public:
    NoteMapper(NoteMappings& noteMappings, KeyboardBar& keyboardBar, CorpusMap& corpusMap, SlicePlayer& slicePlayer);

    void sliceSelected   (int sliceIndex);
    void keyClicked      (int noteNumber);
    void keyRightClicked (int noteNumber);
    void noteReceived    (int noteNumber);

    void unmapSelection ();
    void clearAll       ();
    void showMappings   ();

private:
    void mapNote     (int noteNumber, int sliceIndex);
    void showMapping (int noteNumber, int sliceIndex);
    void unmapNote   (int noteNumber);

    NoteMappings& noteMappings;
    KeyboardBar&  keyboardBar;
    CorpusMap&    corpusMap;
    SlicePlayer&  slicePlayer;
};
