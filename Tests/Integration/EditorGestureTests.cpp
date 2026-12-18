#include "Map/CorpusMap.h"
#include "Editor/PluginEditor.h"
#include "Processor/PluginProcessor.h"
#include "UI/KeyboardBar.h"

#include "TestCorpus.h"
#include "TestProcessor.h"

#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/PianoKeyboard.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

/*
    The mapping gestures and the map's keyboard control, played on the open editor. Mouse events
    go in through the window's ComponentPeer, the way the operating system delivers them, so JUCE
    finds the component under the pointer, turns press and move into mouseDown and mouseDrag, and
    calls each component's own handler before its mouse listeners, which KeyboardBar relies on to
    tell a press from a drag.

    macOS delivers a click to a window only where that window is frontmost on the screen, and JUCE
    checks the same, so the editor opens in an always-on-top window for each test. Without a
    window server to show it on, each test is skipped rather than failed.
*/

namespace
{
    template <typename ComponentType>
    ComponentType* findChild(juce::Component& parent)
    {
        for (juce::Component* child : parent.getChildren()) {
            if (auto* match = dynamic_cast<ComponentType*>(child)) {
                return match;
            }

            if (auto* match = findChild<ComponentType>(*child)) {
                return match;
            }
        }

        return nullptr;
    }

    ArsNovaUI::IconButton* findButton(juce::Component& parent, const juce::String& tooltip)
    {
        for (juce::Component* child : parent.getChildren()) {
            if (auto* button = dynamic_cast<ArsNovaUI::IconButton*>(child); button != nullptr && button->getTooltip() == tooltip) {
                return button;
            }

            if (auto* button = findButton(*child, tooltip)) {
                return button;
            }
        }

        return nullptr;
    }

    struct OpenEditor
    {
        OpenEditor()
        {
            processor.prepareToPlay(sampleRate, blockSize);
            processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeSpreadTestCorpus()));

            editor.reset(processor.createEditorIfNeeded());

            const juce::Rectangle<int> screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;

            editor->setTopLeftPosition(screen.getTopLeft() + juce::Point<int>(windowInset, windowInset));
            editor->setVisible(true);
            editor->addToDesktop(0);
            editor->setAlwaysOnTop(true);
            editor->toFront(false);

            pumpMessagesUntil([] { return false; }, settleMilliseconds);

            map      = findChild<CorpusMap>(*editor);
            keys     = findChild<ArsNovaUI::PianoKeyboard>(*editor);
            keyboard = findChild<KeyboardBar>(*editor);
            unmap    = findButton(*editor, "Unmap the selected note or sample");
            learn    = findButton(*editor, "Map a MIDI note to the selected sample when it is played");
        }

        ~OpenEditor()
        {
            juce::ModifierKeys::currentModifiers = {};

            editor->removeFromDesktop();

            // As a host does before it deletes the editor.
            processor.editorBeingDeleted(editor.get());

            editor.reset();
        }

        // Whether the window is on a screen where a click reaches it.
        bool receivesClicks() const
        {
            return editor->getPeer() != nullptr && map != nullptr && editor->contains(editor->getLocalPoint(map, map->getLocalBounds().getCentre().toFloat()));
        }

        // Where a slice's dot is drawn: the map's 0 to 1 positions fill the map inside its margin,
        // with y pointing up, while the view is neither panned nor zoomed.
        juce::Point<float> dot(int slice) const
        {
            const juce::Rectangle<float> area     = map->getLocalBounds().toFloat().reduced(CorpusMap::margin);
            const juce::Point<float>     position = processor.corpusPublisher.published()->slices[static_cast<size_t>(slice)].position;

            return { area.getX() + position.x * area.getWidth(), area.getBottom() - position.y * area.getHeight() };
        }

        // The middle of a white key, low enough to miss the black keys, which cover the top of the
        // white keys to blackKeyHeightRatio of the height.
        juce::Point<float> key(int note) const
        {
            REQUIRE(! ArsNovaUI::PianoKeyboard::isBlackKey(note));
            REQUIRE(note >= keys->lowestNote);
            REQUIRE(note <= keys->highestNote);

            int whiteIndex = 0;
            int whiteCount = 0;

            for (int other = keys->lowestNote; other <= keys->highestNote; ++other) {
                if (! ArsNovaUI::PianoKeyboard::isBlackKey(other)) {
                    whiteIndex += other < note ? 1 : 0;
                    whiteCount += 1;
                }
            }

            const float whiteWidth = static_cast<float>(keys->getWidth()) / static_cast<float>(whiteCount);

            return { (static_cast<float>(whiteIndex) + 0.5f) * whiteWidth, static_cast<float>(keys->getHeight()) * 0.85f };
        }

        void send(juce::Component& target, juce::Point<float> position, juce::ModifierKeys buttons)
        {
            const juce::Point<float> inWindow = editor->getLocalPoint(&target, position) * editor->getDesktopScaleFactor();

            juce::ModifierKeys::currentModifiers = buttons;

            time += eventSpacingMilliseconds;

            editor->getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, inWindow, buttons, juce::MouseInputSource::defaultPressure,
                                                juce::MouseInputSource::defaultOrientation, time);
        }

        // Spaced well past the double-click interval, so no two clicks count as a double-click.
        void click(juce::Component& target, juce::Point<float> position, juce::ModifierKeys button = juce::ModifierKeys::leftButtonModifier)
        {
            time += clickSpacingMilliseconds;

            send(target, position, {});
            send(target, position, button);
            send(target, position, {});
        }

        void clickDot (int slice) { click(*map, dot(slice)); }
        void clickKey (int note)  { click(*keys, key(note)); }

        void rightClickKey(int note)
        {
            click(*keys, key(note), juce::ModifierKeys::rightButtonModifier);
        }

        void clickButton(ArsNovaUI::IconButton& button)
        {
            click(button, button.getLocalBounds().getCentre().toFloat());
        }

        // Presses the first key, drags across the rest in order and lets go on the last.
        void dragAcrossKeys(const std::vector<int>& notes)
        {
            time += clickSpacingMilliseconds;

            send(*keys, key(notes.front()), {});

            for (int note : notes) {
                send(*keys, key(note), juce::ModifierKeys::leftButtonModifier);
            }

            send(*keys, key(notes.back()), {});
        }

        // Cmd+Z and the like go to the window as the operating system sends them.
        void type(const juce::KeyPress& keyPress)
        {
            editor->getPeer()->handleKeyPress(keyPress);
        }

        // One block's output, which holds what the gestures so far started.
        float renderBlock()
        {
            juce::AudioBuffer<float> buffer(2, blockSize);
            juce::MidiBuffer         midiMessages;

            buffer.clear();

            processor.processBlock(buffer, midiMessages);

            return buffer.getMagnitude(0, blockSize);
        }

        int mapped(int note) const { return processor.noteMappings.sliceFor(note); }

        static constexpr double sampleRate = 44100.0;

        static constexpr int blockSize                = 512;
        static constexpr int windowInset              = 40;
        static constexpr int settleMilliseconds       = 300;
        static constexpr int eventSpacingMilliseconds = 20;
        static constexpr int clickSpacingMilliseconds = 2000;

        KitCatAudioProcessor processor;

        std::unique_ptr<juce::AudioProcessorEditor> editor;

        CorpusMap*                map      = nullptr;
        ArsNovaUI::PianoKeyboard* keys     = nullptr;
        KeyboardBar*              keyboard = nullptr;
        ArsNovaUI::IconButton*    unmap    = nullptr;
        ArsNovaUI::IconButton*    learn    = nullptr;

        juce::int64 time = juce::Time::currentTimeMillis();
    };

    #define OPEN_EDITOR(name)                                                                   \
        OpenEditor name;                                                                        \
        REQUIRE(name.map != nullptr);                                                           \
        REQUIRE(name.keys != nullptr);                                                          \
        REQUIRE(name.keyboard != nullptr);                                                      \
        REQUIRE(name.unmap != nullptr);                                                         \
        REQUIRE(name.learn != nullptr);                                                         \
        if (! name.receivesClicks()) {                                                          \
            SKIP("The editor's window cannot receive clicks here: no window server, or the "    \
                 "window is not frontmost on the screen.");                                     \
        }
}

TEST_CASE("Clicking a key and then a dot maps the key to the dot's slice", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.clickKey(60);

    CHECK(window.keyboard->selectedKey() == 60);
    CHECK(window.mapped(60) == NoteMappings::unmapped);

    window.clickDot(3);

    CHECK(window.mapped(60) == 3);
    CHECK(window.map->getSelectedSlice() == 3);
    CHECK(window.keyboard->selectedKey() == 60);
    CHECK(window.keyboard->isUnmapEnabled());
    CHECK(window.keyboard->getStatus().isNotEmpty());
}

TEST_CASE("Clicking a dot and then keys maps each key clicked to the dot's slice", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.clickDot(3);

    CHECK(window.map->getSelectedSlice() == 3);
    CHECK(window.keyboard->selectedKey() == -1);

    window.clickKey(62);

    CHECK(window.mapped(62) == 3);

    window.clickKey(64);

    CHECK(window.mapped(62) == 3);
    CHECK(window.mapped(64) == 3);
}

TEST_CASE("Dragging across the keys with a dot selected maps only the key pressed", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.processor.noteMappings.map(60, 0);

    window.clickDot(3);
    window.dragAcrossKeys({ 62, 64, 65, 60 });

    CHECK(window.mapped(62) == 3);
    CHECK(window.mapped(64) == NoteMappings::unmapped);
    CHECK(window.mapped(65) == NoteMappings::unmapped);
    CHECK(window.mapped(60) == 0);
}

TEST_CASE("Dragging onto a mapped key plays its slice without selecting it", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.processor.noteMappings.map(60, 0);

    window.renderBlock();

    window.dragAcrossKeys({ 64 });

    REQUIRE(window.renderBlock() == 0.0f);

    window.dragAcrossKeys({ 64, 62, 60 });

    CHECK(window.renderBlock() > 0.0f);
    CHECK(window.keyboard->selectedKey() == 64);
    CHECK(window.map->getSelectedSlice() == -1);
    CHECK(window.mapped(60) == 0);
    CHECK(window.mapped(62) == NoteMappings::unmapped);
    CHECK(window.mapped(64) == NoteMappings::unmapped);
}

TEST_CASE("Right-clicking a mapped key unmaps it, and Cmd+Z and Cmd+Shift+Z undo and redo that", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.clickKey(60);
    window.clickDot(5);

    REQUIRE(window.mapped(60) == 5);

    window.rightClickKey(60);

    CHECK(window.mapped(60) == NoteMappings::unmapped);

    window.type(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0));

    CHECK(window.mapped(60) == 5);

    window.type(juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0));

    CHECK(window.mapped(60) == NoteMappings::unmapped);
}

TEST_CASE("Unmap removes the selected key's mapping and is disabled with nothing to unmap", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.processor.noteMappings.map(60, 2);

    CHECK_FALSE(window.keyboard->isUnmapEnabled());

    window.clickButton(*window.unmap);

    CHECK(window.mapped(60) == 2);

    window.clickKey(60);

    CHECK(window.map->getSelectedSlice() == 2);
    REQUIRE(window.keyboard->isUnmapEnabled());

    window.clickButton(*window.unmap);

    CHECK(window.mapped(60) == NoteMappings::unmapped);
}

TEST_CASE("The learn button turns MIDI learn off and on", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    REQUIRE(window.processor.noteMappings.isLearnEnabled());

    window.clickButton(*window.learn);

    CHECK_FALSE(window.processor.noteMappings.isLearnEnabled());

    window.clickButton(*window.learn);

    CHECK(window.processor.noteMappings.isLearnEnabled());
}

TEST_CASE("A new corpus drops the selected dot, so the next key clicked is not mapped to a slice of the old one", "[editor][mapping]")
{
    OPEN_EDITOR(window)

    window.clickDot(3);

    REQUIRE(window.map->getSelectedSlice() == 3);

    window.processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeSpreadTestCorpus()));
    window.processor.corpusLoader.sendSynchronousChangeMessage();

    CHECK(window.map->getSelectedSlice() == -1);

    window.clickKey(62);

    CHECK(window.mapped(62) == NoteMappings::unmapped);
    CHECK(window.keyboard->selectedKey() == 62);
}

TEST_CASE("The map's arrow keys and Return map the selected key like a click on a dot", "[editor][mapping][keyboard]")
{
    OPEN_EDITOR(window)

    window.clickKey(60);

    // Which component holds keyboard focus depends on the window being the active one, which a
    // test cannot rely on, so the keys go to the map directly.
    REQUIRE(window.map->keyPressed(juce::KeyPress(juce::KeyPress::rightKey)));
    REQUIRE(window.map->keyPressed(juce::KeyPress(juce::KeyPress::upKey)));
    REQUIRE(window.map->getFocusedSlice() == 3);

    REQUIRE(window.map->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)));

    CHECK(window.mapped(60) == 3);
    CHECK(window.map->getSelectedSlice() == 3);
    CHECK(window.renderBlock() > 0.0f);
}
