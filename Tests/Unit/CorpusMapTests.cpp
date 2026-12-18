#include "Map/CorpusMap.h"

#include "Support/TestCorpus.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

/*
    The map's own keyboard and screen-reader control, through its keyPressed and its accessibility
    handler. Which component JUCE sends a key to is JUCE's business; these check what the map does
    with one. The slices sit where makeSpreadTestCorpus puts them. JUCE gives a component an
    accessibility handler only once it is in a window, so the accessibility test adds the map to
    the desktop without showing it.
*/

namespace
{
    struct MapWithCorpus
    {
        MapWithCorpus()
        {
            map.setBounds(0, 0, 400, 300);
            map.showCorpus(corpus, CorpusMap::MapState::Playable);

            map.onSlicePicked   = [this](int slice) { picked.push_back(slice); };
            map.onSliceSelected = [this](int slice) { selected.push_back(slice); };
        }

        bool press(int keyCode)
        {
            return map.keyPressed(juce::KeyPress(keyCode));
        }

        std::shared_ptr<const CorpusAnalysis::Result> corpus = std::make_shared<const CorpusAnalysis::Result>(makeSpreadTestCorpus());

        CorpusMap map;

        std::vector<int> picked;
        std::vector<int> selected;
    };
}

TEST_CASE("The map takes keyboard focus", "[map][keyboard]")
{
    CorpusMap map;

    CHECK(map.getWantsKeyboardFocus());
}

TEST_CASE("The first arrow key focuses the selected slice, or the first one when none is selected", "[map][keyboard]")
{
    MapWithCorpus fixture;

    CHECK(fixture.map.focusedSlice == -1);

    REQUIRE(fixture.press(juce::KeyPress::rightKey));
    CHECK(fixture.map.focusedSlice == 0);

    MapWithCorpus withSelection;

    withSelection.map.showSelection(6);

    REQUIRE(withSelection.press(juce::KeyPress::downKey));
    CHECK(withSelection.map.focusedSlice == 6);
}

TEST_CASE("The arrow keys move the focus to the nearest slice in that direction", "[map][keyboard]")
{
    MapWithCorpus fixture;

    fixture.press(juce::KeyPress::rightKey);

    REQUIRE(fixture.map.focusedSlice == 0);

    SECTION("right goes to the nearer slice ahead before the farther one, then stops at the edge")
    {
        fixture.press(juce::KeyPress::rightKey);
        CHECK(fixture.map.focusedSlice == 5);

        fixture.press(juce::KeyPress::rightKey);
        CHECK(fixture.map.focusedSlice == 1);

        fixture.press(juce::KeyPress::rightKey);
        CHECK(fixture.map.focusedSlice == 1);
    }

    SECTION("up, down and left go to the slice straight ahead rather than one off to the side")
    {
        fixture.press(juce::KeyPress::upKey);
        CHECK(fixture.map.focusedSlice == 3);

        fixture.press(juce::KeyPress::downKey);
        CHECK(fixture.map.focusedSlice == 0);

        fixture.press(juce::KeyPress::downKey);
        CHECK(fixture.map.focusedSlice == 4);

        fixture.press(juce::KeyPress::upKey);
        fixture.press(juce::KeyPress::leftKey);
        CHECK(fixture.map.focusedSlice == 2);
    }

    CHECK(fixture.picked.empty());
    CHECK(fixture.selected.empty());
}

TEST_CASE("Return and Space play and select the focused slice, as a click on it does", "[map][keyboard]")
{
    MapWithCorpus fixture;

    fixture.press(juce::KeyPress::rightKey);
    fixture.press(juce::KeyPress::upKey);

    REQUIRE(fixture.press(juce::KeyPress::returnKey));
    CHECK(fixture.picked == std::vector<int> { 3 });
    CHECK(fixture.selected == std::vector<int> { 3 });

    fixture.press(juce::KeyPress::downKey);

    REQUIRE(fixture.press(juce::KeyPress::spaceKey));
    CHECK(fixture.picked == std::vector<int> { 3, 0 });
    CHECK(fixture.selected == std::vector<int> { 3, 0 });
}

TEST_CASE("Return with nothing focused plays nothing", "[map][keyboard]")
{
    MapWithCorpus fixture;

    fixture.press(juce::KeyPress::returnKey);

    CHECK(fixture.picked.empty());
    CHECK(fixture.selected.empty());
}

TEST_CASE("A frozen map neither moves the focus nor plays from the keys", "[map][keyboard]")
{
    MapWithCorpus fixture;

    fixture.press(juce::KeyPress::rightKey);
    fixture.map.showCorpus(fixture.corpus, CorpusMap::MapState::Frozen);

    fixture.press(juce::KeyPress::upKey);
    CHECK(fixture.map.focusedSlice == 0);

    fixture.press(juce::KeyPress::returnKey);
    CHECK(fixture.picked.empty());
    CHECK(fixture.selected.empty());
}

TEST_CASE("Keys the map does not use, such as Cmd+Z, pass on to the editor", "[map][keyboard]")
{
    MapWithCorpus fixture;

    CHECK_FALSE(fixture.map.keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)));
    CHECK_FALSE(fixture.map.keyPressed(juce::KeyPress('a')));
    CHECK_FALSE(fixture.map.keyPressed(juce::KeyPress(juce::KeyPress::tabKey)));
}

TEST_CASE("A new corpus clears the focus", "[map][keyboard]")
{
    MapWithCorpus fixture;

    fixture.press(juce::KeyPress::rightKey);

    REQUIRE(fixture.map.focusedSlice == 0);

    fixture.map.showCorpus(std::make_shared<const CorpusAnalysis::Result>(makeSpreadTestCorpus()), CorpusMap::MapState::Playable);

    CHECK(fixture.map.focusedSlice == -1);
}

TEST_CASE("A screen reader reads the focused slice and can press it", "[map][accessibility]")
{
    MapWithCorpus fixture;

    fixture.map.addToDesktop(0);

    const juce::ScopeGuard removeFromDesktop { [&fixture] { fixture.map.removeFromDesktop(); } };

    juce::AccessibilityHandler* handler = fixture.map.getAccessibilityHandler();

    REQUIRE(handler != nullptr);
    REQUIRE(handler->getValueInterface() != nullptr);

    CHECK(handler->getValueInterface()->isReadOnly());
    CHECK(handler->getValueInterface()->getCurrentValueAsString() == "No slice");

    fixture.press(juce::KeyPress::rightKey);
    fixture.press(juce::KeyPress::rightKey);

    REQUIRE(fixture.map.focusedSlice == 5);

    const juce::String value = handler->getValueInterface()->getCurrentValueAsString();

    CHECK(value == fixture.map.describeSlice(5));
    CHECK(value.startsWith("Sample #6 from KitCatTestCorpus.wav at "));

    REQUIRE(handler->getActions().contains(juce::AccessibilityActionType::press));
    REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));

    CHECK(fixture.picked == std::vector<int> { 5 });
    CHECK(fixture.selected == std::vector<int> { 5 });
}
