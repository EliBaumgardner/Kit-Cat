#include <catch2/catch_test_macros.hpp>

import "Libraries/JuceInterface.h";
import KitCat.Processor;
import KitCat.Editor;
import std;

namespace
{
struct Session
{
    Session()
    {
        session.corpusChanged(sliceCount);
    }

    static constexpr int sliceCount = 20;

    juce::UndoManager undoManager;

    juce::ValueTree settings { StateIdentifiers::KitCatState };

    NoteMappings noteMappings { settings, undoManager };

    MappingSession session { noteMappings, undoManager };
};
}

TEST_CASE("a key pressed after a slice is selected is mapped to it and plays it", "[mapping]")
{
    Session fixture;

    (void) fixture.session.sliceSelected(4);

    const MappingSession::Result result = fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed);

    CHECK(result.outcome == MappingSession::Outcome::Mapped);
    CHECK(result.playSlice == 4);
    CHECK(fixture.noteMappings.sliceFor(60) == 4);
    CHECK(MappingSession::describe(result) == "Mapped C4 to Sample #5");
}

TEST_CASE("a slice selected after a key is selected is mapped to it", "[mapping]")
{
    Session fixture;

    CHECK(fixture.session.keyPressed(62, KeyboardBar::KeyGesture::Pressed).outcome == MappingSession::Outcome::KeySelected);
    CHECK(fixture.session.sliceSelected(7).outcome == MappingSession::Outcome::Mapped);
    CHECK(fixture.noteMappings.sliceFor(62) == 7);
}

TEST_CASE("with a slice selected, pressing another key maps that key to the same slice", "[mapping]")
{
    Session fixture;

    (void) fixture.session.sliceSelected(4);
    (void) fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed);
    (void) fixture.session.keyPressed(64, KeyboardBar::KeyGesture::Pressed);

    CHECK(fixture.noteMappings.sliceFor(60) == 4);
    CHECK(fixture.noteMappings.sliceFor(64) == 4);
}

TEST_CASE("dragging across keys plays the mapped ones and maps nothing", "[mapping]")
{
    Session fixture;

    (void) fixture.session.sliceSelected(4);
    (void) fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed);

    fixture.noteMappings.map(62, 9);

    const MappingSession::Result mappedKey   = fixture.session.keyPressed(62, KeyboardBar::KeyGesture::Dragged);
    const MappingSession::Result unmappedKey = fixture.session.keyPressed(64, KeyboardBar::KeyGesture::Dragged);

    CHECK(mappedKey.outcome == MappingSession::Outcome::Played);
    CHECK(mappedKey.playSlice == 9);
    CHECK(unmappedKey.outcome == MappingSession::Outcome::None);
    CHECK(fixture.noteMappings.sliceFor(64) == NoteMappings::unmapped);
    CHECK(fixture.noteMappings.sliceFor(62) == 9);
}

TEST_CASE("a new corpus drops the selected slice, so a key pressed afterwards maps nothing", "[mapping]")
{
    Session fixture;

    (void) fixture.session.sliceSelected(15);

    fixture.session.corpusChanged(10);

    CHECK(fixture.session.selectedSlice == -1);
    CHECK(fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed).outcome == MappingSession::Outcome::KeySelected);
    CHECK(fixture.noteMappings.sliceFor(60) == NoteMappings::unmapped);
}

TEST_CASE("a slice outside the corpus can be neither selected nor mapped", "[mapping]")
{
    Session fixture;

    CHECK(fixture.session.sliceSelected(Session::sliceCount).outcome == MappingSession::Outcome::None);
    CHECK(fixture.session.sliceSelected(-1).outcome == MappingSession::Outcome::None);
    CHECK(fixture.session.selectedSlice == -1);
}

TEST_CASE("pressing a mapped key with nothing selected shows and plays its slice", "[mapping]")
{
    Session fixture;

    fixture.noteMappings.map(60, 3);

    const MappingSession::Result result = fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed);

    CHECK(result.outcome == MappingSession::Outcome::Showing);
    CHECK(result.playSlice == 3);
    CHECK(fixture.session.selectedSlice == 3);
}

TEST_CASE("right-clicking a mapped key unmaps it, and undo maps it again", "[mapping]")
{
    Session fixture;

    (void) fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed);
    (void) fixture.session.sliceSelected(3);

    CHECK(fixture.session.keyRightClicked(60).outcome == MappingSession::Outcome::UnmappedNote);
    CHECK(fixture.noteMappings.sliceFor(60) == NoteMappings::unmapped);

    fixture.undoManager.undo();

    CHECK(fixture.noteMappings.sliceFor(60) == 3);

    fixture.undoManager.undo();

    CHECK(fixture.noteMappings.sliceFor(60) == NoteMappings::unmapped);
}

TEST_CASE("Unmap after selecting a mapped slice unmaps the lowest key that plays it", "[mapping]")
{
    Session fixture;

    fixture.noteMappings.map(60, 3);
    fixture.noteMappings.map(64, 3);

    (void) fixture.session.sliceSelected(3);

    REQUIRE(fixture.session.selectedKey == 60);

    CHECK(fixture.session.unmapSelection().outcome == MappingSession::Outcome::UnmappedNote);
    CHECK(fixture.noteMappings.sliceFor(60) == NoteMappings::unmapped);
    CHECK(fixture.noteMappings.sliceFor(64) == 3);
}

TEST_CASE("a played MIDI note maps to the selected slice only while learn is on", "[mapping]")
{
    Session fixture;

    (void) fixture.session.sliceSelected(5);

    fixture.noteMappings.setLearnEnabled(false);

    CHECK(fixture.session.noteReceived(67).outcome == MappingSession::Outcome::None);
    CHECK(fixture.noteMappings.sliceFor(67) == NoteMappings::unmapped);

    fixture.noteMappings.setLearnEnabled(true);

    CHECK(fixture.session.noteReceived(67).outcome == MappingSession::Outcome::Mapped);
    CHECK(fixture.noteMappings.sliceFor(67) == 5);
}

TEST_CASE("Clear all unmaps everything and clears both selections", "[mapping]")
{
    Session fixture;

    (void) fixture.session.sliceSelected(5);
    (void) fixture.session.keyPressed(60, KeyboardBar::KeyGesture::Pressed);

    CHECK(fixture.session.clearAll().outcome == MappingSession::Outcome::Cleared);
    CHECK(fixture.noteMappings.sliceFor(60) == NoteMappings::unmapped);
    CHECK(fixture.session.selectedKey == -1);
    CHECK(fixture.session.selectedSlice == -1);
    CHECK_FALSE(fixture.session.canUnmap());
}
