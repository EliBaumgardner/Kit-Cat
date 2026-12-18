#include "Editor/CorpusMap.h"
#include "Editor/KeyboardBar.h"
#include "Editor/PluginEditor.h"
#include "Processor/PluginProcessor.h"

#include "Support/TestCorpus.h"
#include "Support/TestProcessor.h"

#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/PianoKeyboard.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

/*
    The mapping gestures played on the editor, checking that its wiring turns them into edits of
    the note mappings, the selection it shows and the sound it starts. The editor is built as a
    host builds it but never put on the desktop, so no window opens and the tests run the same
    with the screen locked or in CI.

    A click on a dot or a button goes to that component's own mouseDown and mouseUp, with an
    event made at the point clicked. A key goes in through the keyboard bar's onKeyPressed and
    onKeyRightClicked, the bar's whole output: which gesture a key press was is the bar's own
    concern. Cmd+Z goes to the editor's keyPressed, and the map's own keys to the map.

    dot is where a slice's dot is drawn while the view is neither panned nor zoomed: the map's 0
    to 1 positions fill the map inside its margin, with y pointing up. renderBlock returns one
    block's output, which holds what the gestures so far started. The fixture closes the editor
    as a host does, through editorBeingDeleted.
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

    juce::MouseEvent mouseEventAt(juce::Component& target, juce::Point<float> position, juce::ModifierKeys buttons)
    {
        const juce::Time now = juce::Time::getCurrentTime();

        return { juce::Desktop::getInstance().getMainMouseSource(),
                 position,
                 buttons,
                 juce::MouseInputSource::defaultPressure,
                 juce::MouseInputSource::defaultOrientation,
                 juce::MouseInputSource::defaultRotation,
                 juce::MouseInputSource::defaultTiltX,
                 juce::MouseInputSource::defaultTiltY,
                 &target,
                 &target,
                 now,
                 position,
                 now,
                 1,
                 false };
    }

    void click(juce::Component& target, juce::Point<float> position)
    {
        target.mouseDown(mouseEventAt(target, position, juce::ModifierKeys::leftButtonModifier));
        target.mouseUp  (mouseEventAt(target, position, {}));
    }

    struct HeadlessEditor
    {
        HeadlessEditor()
        {
            processor.prepareToPlay(sampleRate, blockSize);
            processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeSpreadTestCorpus()));

            editor.reset(processor.createEditorIfNeeded());

            map      = findChild<CorpusMap>(*editor);
            keyboard = findChild<KeyboardBar>(*editor);

            if (keyboard != nullptr) {
                keys  = &keyboard->pianoKeyboard;
                unmap = keyboard->unmapButton;
                learn = keyboard->learnButton;
            }
        }

        ~HeadlessEditor()
        {
            processor.editorBeingDeleted(editor.get());

            editor.reset();
        }

        juce::Point<float> dot(int slice) const
        {
            const juce::Rectangle<float> area     = map->getLocalBounds().toFloat().reduced(CorpusMap::margin);
            const juce::Point<float>     position = processor.corpusPublisher.published->slices[static_cast<size_t>(slice)].position;

            return { area.getX() + position.x * area.getWidth(), area.getBottom() - position.y * area.getHeight() };
        }

        void clickDot(int slice) { click(*map, dot(slice)); }

        void clickButton(ArsNovaUI::IconButton& button) { click(button, button.getLocalBounds().getCentre().toFloat()); }

        void pressKey (int note) { keyboard->onKeyPressed(note, KeyboardBar::KeyGesture::Pressed); }
        void dragOnto (int note) { keyboard->onKeyPressed(note, KeyboardBar::KeyGesture::Dragged); }

        void rightClickKey(int note) { keyboard->onKeyRightClicked(note); }

        bool type(const juce::KeyPress& keyPress) { return editor->keyPressed(keyPress); }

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
        static constexpr int    blockSize  = 512;

        KitCatAudioProcessor processor;

        std::unique_ptr<juce::AudioProcessorEditor> editor;

        CorpusMap*                map      = nullptr;
        ArsNovaUI::PianoKeyboard* keys     = nullptr;
        KeyboardBar*              keyboard = nullptr;
        ArsNovaUI::IconButton*    unmap    = nullptr;
        ArsNovaUI::IconButton*    learn    = nullptr;
    };

    #define BUILD_EDITOR(name)               \
        HeadlessEditor name;                 \
        REQUIRE(name.map != nullptr);        \
        REQUIRE(name.keyboard != nullptr);   \
        REQUIRE(name.unmap != nullptr);      \
        REQUIRE(name.learn != nullptr);      \
        REQUIRE(name.editor->getPeer() == nullptr);
}

TEST_CASE("Pressing a key and then clicking a dot maps the key to the dot's slice", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    editor.pressKey(60);

    CHECK(editor.keys->selectedKey == 60);
    CHECK(editor.mapped(60) == NoteMappings::unmapped);

    editor.clickDot(3);

    CHECK(editor.mapped(60) == 3);
    CHECK(editor.map->selectedSlice == 3);
    CHECK(editor.keys->selectedKey == 60);
    CHECK(editor.unmap->isEnabled());
    CHECK(editor.keyboard->statusLabel.getText().isNotEmpty());
    CHECK(editor.renderBlock() > 0.0f);
}

TEST_CASE("Clicking a dot and then pressing keys maps each key pressed to the dot's slice", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    editor.clickDot(3);

    CHECK(editor.map->selectedSlice == 3);
    CHECK(editor.keys->selectedKey == -1);

    editor.pressKey(62);

    CHECK(editor.mapped(62) == 3);

    editor.pressKey(64);

    CHECK(editor.mapped(62) == 3);
    CHECK(editor.mapped(64) == 3);
}

TEST_CASE("Dragging onto a mapped key plays its slice without mapping or selecting it", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    editor.processor.noteMappings.map(60, 0);

    editor.renderBlock();

    editor.pressKey(64);

    REQUIRE(editor.renderBlock() == 0.0f);

    editor.dragOnto(62);
    editor.dragOnto(60);

    CHECK(editor.renderBlock() > 0.0f);
    CHECK(editor.keys->selectedKey == 64);
    CHECK(editor.map->selectedSlice == -1);
    CHECK(editor.mapped(60) == 0);
    CHECK(editor.mapped(62) == NoteMappings::unmapped);
    CHECK(editor.mapped(64) == NoteMappings::unmapped);
}

TEST_CASE("Right-clicking a mapped key unmaps it, and Cmd+Z and Cmd+Shift+Z undo and redo that", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    editor.pressKey(60);
    editor.clickDot(5);

    REQUIRE(editor.mapped(60) == 5);

    editor.rightClickKey(60);

    CHECK(editor.mapped(60) == NoteMappings::unmapped);

    CHECK(editor.type(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)));
    CHECK(editor.mapped(60) == 5);

    CHECK(editor.type(juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)));
    CHECK(editor.mapped(60) == NoteMappings::unmapped);
}

TEST_CASE("Unmap is enabled only with a mapping to remove, and removes the selected key's", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    editor.processor.noteMappings.map(60, 2);

    CHECK_FALSE(editor.unmap->isEnabled());

    editor.pressKey(60);

    CHECK(editor.map->selectedSlice == 2);
    REQUIRE(editor.unmap->isEnabled());

    editor.clickButton(*editor.unmap);

    CHECK(editor.mapped(60) == NoteMappings::unmapped);
}

TEST_CASE("The learn button turns MIDI learn off and on", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    REQUIRE(editor.processor.noteMappings.isLearnEnabled());

    editor.clickButton(*editor.learn);

    CHECK_FALSE(editor.processor.noteMappings.isLearnEnabled());

    editor.clickButton(*editor.learn);

    CHECK(editor.processor.noteMappings.isLearnEnabled());
}

TEST_CASE("A new corpus drops the selected dot, so the next key pressed is not mapped to a slice of the old one", "[editor][mapping]")
{
    BUILD_EDITOR(editor)

    editor.clickDot(3);

    REQUIRE(editor.map->selectedSlice == 3);

    editor.processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeSpreadTestCorpus()));
    editor.processor.corpusLoader.sendSynchronousChangeMessage();

    CHECK(editor.map->selectedSlice == -1);

    editor.pressKey(62);

    CHECK(editor.mapped(62) == NoteMappings::unmapped);
    CHECK(editor.keys->selectedKey == 62);
}

TEST_CASE("The map's arrow keys and Return map the selected key like a click on a dot", "[editor][mapping][keyboard]")
{
    BUILD_EDITOR(editor)

    editor.pressKey(60);

    REQUIRE(editor.map->keyPressed(juce::KeyPress(juce::KeyPress::rightKey)));
    REQUIRE(editor.map->keyPressed(juce::KeyPress(juce::KeyPress::upKey)));
    REQUIRE(editor.map->focusedSlice == 3);

    REQUIRE(editor.map->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)));

    CHECK(editor.mapped(60) == 3);
    CHECK(editor.map->selectedSlice == 3);
    CHECK(editor.renderBlock() > 0.0f);
}
