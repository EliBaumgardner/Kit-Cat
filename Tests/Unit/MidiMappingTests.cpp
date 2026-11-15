#include <catch2/catch_test_macros.hpp>

#include "Plugin/PluginProcessor.h"
#include "TestCorpus.h"
#include <ArsNovaUI/PianoKeyboard.h>

TEST_CASE("PianoKeyboard calculates note types, names, ranges, and mappings correctly", "[piano]")
{
    // 1. Note types: natural vs accidental
    for (int octave = 0; octave < 10; ++octave) {
        const int base = octave * 12;

        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 0));  // C
        CHECK(ArsNovaUI::PianoKeyboard::isBlackKey(base + 1));        // C#
        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 2));  // D
        CHECK(ArsNovaUI::PianoKeyboard::isBlackKey(base + 3));        // D#
        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 4));  // E
        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 5));  // F
        CHECK(ArsNovaUI::PianoKeyboard::isBlackKey(base + 6));        // F#
        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 7));  // G
        CHECK(ArsNovaUI::PianoKeyboard::isBlackKey(base + 8));        // G#
        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 9));  // A
        CHECK(ArsNovaUI::PianoKeyboard::isBlackKey(base + 10));       // A#
        CHECK_FALSE(ArsNovaUI::PianoKeyboard::isBlackKey(base + 11)); // B
    }

    // 2. Note names
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(60) == "C4");
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(61) == "C#4");
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(69) == "A4");
    CHECK(ArsNovaUI::PianoKeyboard::getNoteName(24) == "C1");

    // 3. Component state and mappings
    ArsNovaUI::PianoKeyboard keyboard;

    CHECK(keyboard.getLowestNote() == ArsNovaUI::PianoKeyboard::defaultLowestNote);
    CHECK(keyboard.getHighestNote() == ArsNovaUI::PianoKeyboard::defaultHighestNote);

    keyboard.shiftOctave(1);
    CHECK(keyboard.getLowestNote() == ArsNovaUI::PianoKeyboard::defaultLowestNote + 12);
    CHECK(keyboard.getHighestNote() == ArsNovaUI::PianoKeyboard::defaultHighestNote + 12);

    keyboard.shiftOctave(-1);
    CHECK(keyboard.getLowestNote() == ArsNovaUI::PianoKeyboard::defaultLowestNote);

    CHECK_FALSE(keyboard.isKeyMapped(60));
    keyboard.setKeyMapped(60, true, juce::Colours::red);
    CHECK(keyboard.isKeyMapped(60));
    CHECK(keyboard.getKeyMarkerColour(60) == juce::Colours::red);

    keyboard.setSelectedKey(60);
    CHECK(keyboard.getSelectedKey() == 60);

    keyboard.clearSelection();
    CHECK(keyboard.getSelectedKey() == -1);

    keyboard.clearAllMappings();
    CHECK_FALSE(keyboard.isKeyMapped(60));
}

TEST_CASE("KitCatAudioProcessor manages and serializes MIDI mappings", "[midi]")
{
    KitCatAudioProcessor processor;

    // All notes default to unmapped
    for (int note = 0; note < 128; ++note) {
        CHECK(processor.getNoteMapping(note) == -1);
    }

    // Map a couple notes
    processor.setNoteMapping(60, 4);
    processor.setNoteMapping(64, 9);

    CHECK(processor.getNoteMapping(60) == 4);
    CHECK(processor.getNoteMapping(64) == 9);
    CHECK(processor.getNoteMapping(62) == -1);

    const juce::String serialized = processor.serializeMappings();
    CHECK(serialized.contains("60:4"));
    CHECK(serialized.contains("64:9"));

    // Deserialization restores mappings
    KitCatAudioProcessor restoredProcessor;
    restoredProcessor.deserializeMappings(serialized);
    CHECK(restoredProcessor.getNoteMapping(60) == 4);
    CHECK(restoredProcessor.getNoteMapping(64) == 9);
    CHECK(restoredProcessor.getNoteMapping(62) == -1);

    // Clear note mapping
    processor.clearNoteMapping(60);
    CHECK(processor.getNoteMapping(60) == -1);
    CHECK(processor.getNoteMapping(64) == 9);

    // Clear slice mappings
    processor.setNoteMapping(67, 9);
    processor.clearSliceMappings(9);
    CHECK(processor.getNoteMapping(64) == -1);
    CHECK(processor.getNoteMapping(67) == -1);

    // Clear all
    processor.setNoteMapping(60, 1);
    processor.setNoteMapping(62, 2);
    processor.clearAllMappings();
    CHECK(processor.getNoteMapping(60) == -1);
    CHECK(processor.getNoteMapping(62) == -1);
}

TEST_CASE("MIDI note-on triggers mapped slices and sends UI bridge events", "[midi][playback]")
{
    KitCatAudioProcessor processor;
    processor.prepareToPlay(44100.0, 512);

    // Publish a synthetic corpus with 8 slices
    std::shared_ptr<CorpusAnalysis::Result> corpus = std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(8, 42));
    processor.corpusPublisher.publish(corpus);

    // Map note 60 to slice 2
    processor.setNoteMapping(60, 2);

    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();

    juce::MidiBuffer midiMessages;
    midiMessages.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);

    processor.processBlock(buffer, midiMessages);

    // Verify audio output is produced
    float maxSample = 0.0f;
    for (int sample = 0; sample < 512; ++sample) {
        maxSample = std::max(maxSample, std::abs(buffer.getSample(0, sample)));
    }
    CHECK(maxSample > 0.0f);

    // Verify UI bridge received flash for slice 2
    bool flashReceived = false;
    processor.audioUIBridge.flashFifo.drain([&flashReceived](const AudioUIBridge::SliceFlash& flash) {
        if (flash.sliceIndex == 2) {
            flashReceived = true;
        }
    });
    CHECK(flashReceived);

    // Verify UI bridge received MIDI note event for note 60
    bool noteOnReceived = false;
    processor.audioUIBridge.midiFifo.drain([&noteOnReceived](const AudioUIBridge::MidiNoteEvent& event) {
        if (event.noteNumber == 60 && event.isNoteOn) {
            noteOnReceived = true;
        }
    });
    CHECK(noteOnReceived);
}
