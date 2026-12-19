#include <catch2/catch_test_macros.hpp>
#include <juce_graphics/juce_graphics.h>

import KitCat.Analysis;
import KitCat.Processor;
import KitCat.TestSupport;
import KitCat.Interface;
import std;

static int mappedNoteCount(const NoteMappings& noteMappings)
{
    int count = 0;

    for (int note = 0; note < NoteMappings::noteCount; ++note) {
        if (noteMappings.sliceFor(note) != NoteMappings::unmapped) {
            count += 1;
        }
    }

    return count;
}

TEST_CASE("PianoKeyboard treats the sharps and flats of every octave as black keys and the naturals as white", "[piano]")
{
    constexpr int octaveCount    = 10;
    constexpr int notesPerOctave = 12;

    const bool expectedBlack[notesPerOctave] = { false, true, false, true, false, false, true, false, true, false, true, false };

    for (int octave = 0; octave < octaveCount; ++octave) {
        for (int pitchClass = 0; pitchClass < notesPerOctave; ++pitchClass) {
            const int noteNumber = octave * notesPerOctave + pitchClass;

            CHECK(ArsNovaUI::PianoKeyboard::isBlackKey(noteNumber) == expectedBlack[pitchClass]);
        }
    }
}

TEST_CASE("PianoKeyboard names note 60 C4, note 61 C#4, note 69 A4 and note 24 C1", "[piano]")
{
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(60) == "C4");
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(61) == "C#4");
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(69) == "A4");
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(24) == "C1");
}

TEST_CASE("PianoKeyboard moves both ends of its range up 12 notes for one octave and back down again", "[piano]")
{
    constexpr int notesPerOctave = 12;

    ArsNovaUI::PianoKeyboard keyboard;

    keyboard.shiftOctave(1);

    CHECK(keyboard.lowestNote == ArsNovaUI::PianoKeyboard::defaultLowestNote + notesPerOctave);
    CHECK(keyboard.highestNote == ArsNovaUI::PianoKeyboard::defaultHighestNote + notesPerOctave);

    keyboard.shiftOctave(-1);

    CHECK(keyboard.lowestNote == ArsNovaUI::PianoKeyboard::defaultLowestNote);
    CHECK(keyboard.highestNote == ArsNovaUI::PianoKeyboard::defaultHighestNote);
}

TEST_CASE("PianoKeyboard reports a mapped key with the marker colour it was given", "[piano]")
{
    ArsNovaUI::PianoKeyboard keyboard;

    CHECK_FALSE(keyboard.isKeyMapped(60));

    keyboard.setKeyMapped(60, true, juce::Colours::red);

    CHECK(keyboard.isKeyMapped(60));
    CHECK(keyboard.getKeyMarkerColour(60) == juce::Colours::red);
}

TEST_CASE("PianoKeyboard reports no key as mapped after its mappings are cleared", "[piano]")
{
    ArsNovaUI::PianoKeyboard keyboard;

    keyboard.setKeyMapped(60, true, juce::Colours::red);
    keyboard.clearAllMappings();

    CHECK_FALSE(keyboard.isKeyMapped(60));
}

TEST_CASE("PianoKeyboard reports the key it was told to select", "[piano]")
{
    ArsNovaUI::PianoKeyboard keyboard;

    keyboard.setSelectedKey(60);

    CHECK(keyboard.selectedKey == 60);
}

TEST_CASE("PianoKeyboard reports no selected key after its selection is cleared", "[piano]")
{
    ArsNovaUI::PianoKeyboard keyboard;

    keyboard.setSelectedKey(60);
    keyboard.clearSelection();

    CHECK(keyboard.selectedKey == -1);
}

TEST_CASE("NoteMappings starts with every note unmapped", "[midi]")
{
    KitCatAudioProcessor processor;

    CHECK(mappedNoteCount(processor.noteMappings) == 0);
}

TEST_CASE("NoteMappings reads back the slices of the notes it mapped and leaves another note unmapped", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(60, 4);
    processor.noteMappings.map(64, 9);

    CHECK(processor.noteMappings.sliceFor(60) == 4);
    CHECK(processor.noteMappings.sliceFor(64) == 9);
    CHECK(processor.noteMappings.sliceFor(62) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings writes the mapped notes in ascending order to the MidiMappings property", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(64, 9);
    processor.noteMappings.map(60, 4);

    CHECK(processor.settings[StateIdentifiers::MidiMappings].toString() == "60:4,64:9");
}

TEST_CASE("NoteMappings gives the lowest note mapped to a slice", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(67, 9);
    processor.noteMappings.map(64, 9);
    processor.noteMappings.map(62, 3);

    CHECK(processor.noteMappings.firstNoteFor(9) == 64);
}

TEST_CASE("NoteMappings gives unmapped as the first note of a slice no note plays", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(64, 9);

    CHECK(processor.noteMappings.firstNoteFor(5) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings unmaps one note and leaves the others", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(60, 4);
    processor.noteMappings.map(64, 9);
    processor.noteMappings.unmapNote(60);

    CHECK(processor.noteMappings.sliceFor(60) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(64) == 9);
}

TEST_CASE("NoteMappings unmaps every note that plays a slice and leaves the others", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(60, 9);
    processor.noteMappings.map(64, 9);
    processor.noteMappings.map(67, 2);
    processor.noteMappings.unmapSlice(9);

    CHECK(processor.noteMappings.sliceFor(60) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(64) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(67) == 2);
}

TEST_CASE("NoteMappings clears every note", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(60, 1);
    processor.noteMappings.map(62, 2);
    processor.noteMappings.clear();

    CHECK(mappedNoteCount(processor.noteMappings) == 0);
}

TEST_CASE("NoteMappings takes a mapping back when the edit is undone", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.undoManager.beginNewTransaction();

    processor.noteMappings.map(60, 4);
    processor.undoManager.undo();

    CHECK(processor.noteMappings.sliceFor(60) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings returns a mapping when the undone edit is redone", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.undoManager.beginNewTransaction();

    processor.noteMappings.map(60, 4);
    processor.undoManager.undo();
    processor.undoManager.redo();

    CHECK(processor.noteMappings.sliceFor(60) == 4);
}

TEST_CASE("NoteMappings survive saving the state of one processor and restoring it on another", "[midi]")
{
    KitCatAudioProcessor processor;
    KitCatAudioProcessor restoredProcessor;

    juce::MemoryBlock state;

    processor.noteMappings.map(60, 4);
    processor.noteMappings.map(64, 9);

    processor.getStateInformation(state);

    const int stateSize = static_cast<int>(state.getSize());

    restoredProcessor.setStateInformation(state.getData(), stateSize);

    CHECK(restoredProcessor.noteMappings.sliceFor(60) == 4);
    CHECK(restoredProcessor.noteMappings.sliceFor(64) == 9);
    CHECK(restoredProcessor.noteMappings.sliceFor(62) == NoteMappings::unmapped);
}

TEST_CASE("Restoring a state saved without colour presets keeps the processor's presets", "[state]")
{
    const juce::Identifier presetType { "Preset" };

    KitCatAudioProcessor processor;

    juce::ValueTree savedSettings { StateIdentifiers::KitCatState };

    juce::MemoryBlock state;

    const std::unique_ptr<juce::XmlElement> savedXml = savedSettings.createXml();

    processor.colourPresets.addChild(juce::ValueTree(presetType), -1, nullptr);

    juce::AudioProcessor::copyXmlToBinary(*savedXml, state);

    const int stateSize = static_cast<int>(state.getSize());

    processor.setStateInformation(state.getData(), stateSize);

    CHECK(processor.colourPresets.getNumChildren() == 1);
}

TEST_CASE("NoteMappings ignores a pair whose note is above 127 and maps the valid pair beside it", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.settings.setProperty(StateIdentifiers::MidiMappings, "128:3,60:4", nullptr);

    CHECK(processor.noteMappings.sliceFor(60) == 4);
    CHECK(processor.noteMappings.firstNoteFor(3) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings ignores a pair whose slice is negative and maps the valid pair beside it", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.settings.setProperty(StateIdentifiers::MidiMappings, "61:-2,60:4", nullptr);

    CHECK(processor.noteMappings.sliceFor(60) == 4);
    CHECK(processor.noteMappings.sliceFor(61) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings ignores a pair without a colon and maps the valid pair beside it", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.settings.setProperty(StateIdentifiers::MidiMappings, "62,60:4", nullptr);

    CHECK(processor.noteMappings.sliceFor(60) == 4);
    CHECK(processor.noteMappings.sliceFor(62) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings calls onChanged once for a change that alters the table", "[midi]")
{
    int changeCount = 0;

    KitCatAudioProcessor processor;

    processor.noteMappings.onChanged = [&changeCount] { changeCount += 1; };

    processor.noteMappings.map(60, 4);

    CHECK(changeCount == 1);
}

TEST_CASE("A note-on for a mapped note produces sound, a flash for its slice and a note event for its key", "[midi][playback]")
{
    constexpr int blockSize = 512;

    KitCatAudioProcessor processor;

    std::shared_ptr<CorpusAnalysis::Result> corpus = std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(8, 42));

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midiMessages;

    bool flashReceived  = false;
    bool noteOnReceived = false;

    processor.prepareToPlay(44100.0, blockSize);

    processor.corpusPublisher.publish(corpus);

    processor.noteMappings.map(60, 2);

    buffer.clear();

    midiMessages.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);

    processor.processBlock(buffer, midiMessages);

    processor.audioUIBridge.flashes.drain([&flashReceived](const AudioUIBridge::SliceFlash& flash) {
        if (flash.sliceIndex == 2) {
            flashReceived = true;
        }
    });

    processor.audioUIBridge.midiNotes.drain([&noteOnReceived](const AudioUIBridge::MidiNoteEvent& event) {
        if (event.noteNumber == 60 && event.kind == AudioUIBridge::NoteKind::NoteOn) {
            noteOnReceived = true;
        }
    });

    CHECK(buffer.getMagnitude(0, blockSize) > 0.0f);
    CHECK(flashReceived);
    CHECK(noteOnReceived);
}

TEST_CASE("A note-on for an unmapped note produces silence and no flash and still reports its key", "[midi][playback]")
{
    constexpr int blockSize = 512;

    KitCatAudioProcessor processor;

    std::shared_ptr<CorpusAnalysis::Result> corpus = std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(8, 42));

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midiMessages;

    bool flashReceived  = false;
    bool noteOnReceived = false;

    processor.prepareToPlay(44100.0, blockSize);

    processor.corpusPublisher.publish(corpus);

    buffer.clear();

    midiMessages.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);

    processor.processBlock(buffer, midiMessages);

    processor.audioUIBridge.flashes.drain([&flashReceived](const AudioUIBridge::SliceFlash& flash) {
        flashReceived = true;
    });

    processor.audioUIBridge.midiNotes.drain([&noteOnReceived](const AudioUIBridge::MidiNoteEvent& event) {
        if (event.noteNumber == 60 && event.kind == AudioUIBridge::NoteKind::NoteOn) {
            noteOnReceived = true;
        }
    });

    CHECK(buffer.getMagnitude(0, blockSize) == 0.0f);
    CHECK_FALSE(flashReceived);
    CHECK(noteOnReceived);
}

TEST_CASE("NoteMappings ignores a pair whose slice is not a whole number or is too large", "[midi]")
{
    KitCatAudioProcessor processor;

    processor.settings.setProperty(StateIdentifiers::MidiMappings, "61:abc,62:4x,63:99999999999,64:2147483647,60:4", nullptr);

    CHECK(processor.noteMappings.sliceFor(60) == 4);
    CHECK(processor.noteMappings.sliceFor(61) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(62) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(63) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(64) == NoteMappings::unmapped);
}

TEST_CASE("NoteMappings gives unmapped for a note outside MIDI's range", "[midi]")
{
    KitCatAudioProcessor processor;

    CHECK(processor.noteMappings.sliceFor(-1) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.sliceFor(128) == NoteMappings::unmapped);
}

TEST_CASE("A note mapped to a slice the corpus does not have plays nothing and flashes nothing", "[midi][playback]")
{
    constexpr int blockSize = 512;

    KitCatAudioProcessor processor;

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midiMessages;

    bool flashReceived = false;

    processor.prepareToPlay(44100.0, blockSize);
    processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(8, 42)));
    processor.noteMappings.map(60, 50);

    buffer.clear();

    midiMessages.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);

    processor.processBlock(buffer, midiMessages);

    processor.audioUIBridge.flashes.drain([&flashReceived](const AudioUIBridge::SliceFlash&) { flashReceived = true; });

    CHECK(buffer.getMagnitude(0, blockSize) == 0.0f);
    CHECK_FALSE(flashReceived);
}

TEST_CASE("A note-on with velocity 0 is a note-off, and short or system messages are ignored", "[midi]")
{
    constexpr int blockSize = 512;

    KitCatAudioProcessor processor;

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midiMessages;

    const juce::uint8 sysex[] = { 0xf0, 0x7e, 0x00, 0x09, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0xf7 };

    int noteOns  = 0;
    int noteOffs = 0;

    processor.prepareToPlay(44100.0, blockSize);
    processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(8, 42)));
    processor.noteMappings.map(60, 2);

    buffer.clear();

    midiMessages.addEvent(juce::MidiMessage(0x90, 60, 0), 0);
    midiMessages.addEvent(juce::MidiMessage::programChange(1, 5), 1);
    midiMessages.addEvent(sysex, static_cast<int>(sizeof(sysex)), 2);

    processor.processBlock(buffer, midiMessages);

    processor.audioUIBridge.midiNotes.drain([&](const AudioUIBridge::MidiNoteEvent& event) {
        if (event.kind == AudioUIBridge::NoteKind::NoteOn) {
            noteOns += 1;
        } else {
            noteOffs += 1;
        }
    });

    CHECK(noteOns == 0);
    CHECK(noteOffs == 1);
    CHECK(buffer.getMagnitude(0, blockSize) == 0.0f);
}

TEST_CASE("A note-on late in the block starts its slice at its own sample", "[midi][playback]")
{
    constexpr int blockSize = 512;
    constexpr int noteTime  = 400;

    KitCatAudioProcessor processor;

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midiMessages;

    processor.prepareToPlay(44100.0, blockSize);
    processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(8, 42)));
    processor.noteMappings.map(60, 2);

    buffer.clear();

    midiMessages.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), noteTime);

    processor.processBlock(buffer, midiMessages);

    CHECK(buffer.getMagnitude(0, 0, noteTime) == 0.0f);
    CHECK(buffer.getMagnitude(0, noteTime, blockSize - noteTime) > 0.0f);
}
