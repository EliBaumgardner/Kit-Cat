#include <catch2/catch_test_macros.hpp>

import "Libraries/JuceInterface.h";
import KitCat.Analysis;
import KitCat.Processor;
import KitCat.Editor;
import KitCat.Plugin;
import KitCat.TestSupport;
import std;

/*
    Patches: a file holding a whole Kit-Cat state, saved and opened through the processor and the
    PatchControls in the corpus bar. JuceTestMain points PatchFiles' folders at a temporary folder,
    so the patches and the recent list written here never reach the user's own.

    analyseTone analyses a one-second tone cut into grains and waits for it, so a patch has an
    analysis to hold. settle runs the message loop long enough for the parameters' tree to catch up
    with their values, which is when an edit to a setting reaches UnsavedChanges.
*/

namespace
{
void analyseTone(KitCatAudioProcessor& processor, const juce::File& folder)
{
    REQUIRE(writeWav(folder.getChildFile("tone.wav"), makeSine(440.0, 44100.0, 44100), 44100.0));

    setParameter(processor, StateIdentifiers::SlicingMode, 1.0f);
    setParameter(processor, StateIdentifiers::GrainSizeMilliseconds, 40.0f);
    setParameter(processor, StateIdentifiers::GrainHopMilliseconds, 20.0f);

    processor.corpusLoader.analyse(folder);

    REQUIRE(pumpMessagesUntil([&processor] { return processor.corpusLoader.state == CorpusLoader::AnalysisState::Idle; }));
    INFO(processor.corpusLoader.statusText);
    REQUIRE(processor.corpusPublisher.published != nullptr);
}

void settle()
{
    const juce::uint32 end = juce::Time::getMillisecondCounter() + 300;

    (void) pumpMessagesUntil([end] { return juce::Time::getMillisecondCounter() >= end; });
}

bool waitForLoader(KitCatAudioProcessor& processor)
{
    return pumpMessagesUntil([&processor] { return processor.corpusLoader.state == CorpusLoader::AnalysisState::Idle; });
}

juce::MemoryBlock readFile(const juce::File& file)
{
    juce::MemoryBlock data;

    REQUIRE(file.loadFileAsData(data));

    return data;
}

bool hasChanges(KitCatAudioProcessor& processor)
{
    return processor.patchFiles.unsavedChanges.hasChanges.load();
}

juce::File patchFile(KitCatAudioProcessor& processor)
{
    return juce::File(processor.patchFiles.patch[StateIdentifiers::PatchFile].toString());
}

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
        auto* button = dynamic_cast<ArsNovaUI::IconButton*>(child);

        if (button != nullptr && button->getTooltip() == tooltip) {
            return button;
        }

        if (auto* match = findButton(*child, tooltip)) {
            return match;
        }
    }

    return nullptr;
}

struct HeadlessEditor
{
    HeadlessEditor()
    {
        editor.reset(processor.createEditorAndMakeActive());

        if (editor != nullptr) {
            patchControls = findChild<PatchControls>(*editor);
        }
    }

    ~HeadlessEditor()
    {
        processor.editorBeingDeleted(editor.get());

        editor.reset();
    }

    KitCatPlugin processor;

    std::unique_ptr<juce::AudioProcessorEditor> editor;

    PatchControls* patchControls = nullptr;
};
}

TEST_CASE("a saved patch holds the analysis, the note mappings and the settings, and another processor opens all three", "[patch]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor saved;

    analyseTone(saved, temporary.folder);

    saved.noteMappings.map(60, 3);
    saved.noteMappings.setLearnEnabled(false);

    setParameter(saved, StateIdentifiers::FadeMilliseconds, 25.0f);

    REQUIRE(saved.savePatchFile());

    const juce::File file = patchFile(saved);

    CHECK(file.existsAsFile());
    CHECK(file.getParentDirectory() == saved.patchFiles.patchFolder);
    CHECK(file.hasFileExtension(PatchFiles::patchExtension));

    KitCatAudioProcessor opened;

    CHECK(opened.loadPatchData(readFile(file)).isEmpty());

    REQUIRE(waitForLoader(opened));
    REQUIRE(opened.corpusPublisher.published != nullptr);

    CHECK(opened.corpusPublisher.published->slices.size() == saved.corpusPublisher.published->slices.size());
    CHECK(opened.noteMappings.sliceFor(60) == 3);
    CHECK_FALSE(opened.noteMappings.isLearnEnabled());
    CHECK(parameterValue(opened, StateIdentifiers::FadeMilliseconds) == 25.0f);
    CHECK(parameterValue(opened, StateIdentifiers::SlicingMode) == 1.0f);
}

TEST_CASE("an edit marks the patch unsaved, saving clears it, and opening a patch is no edit", "[patch]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    CHECK_FALSE(hasChanges(processor));

    analyseTone(processor, temporary.folder);

    CHECK(hasChanges(processor));

    REQUIRE(processor.savePatchFile());

    CHECK_FALSE(hasChanges(processor));

    setParameter(processor, StateIdentifiers::PitchWeight, 0.25f);

    CHECK(pumpMessagesUntil([&processor] { return hasChanges(processor); }));

    REQUIRE(processor.savePatchFile());

    processor.noteMappings.map(62, 1);

    CHECK(hasChanges(processor));

    const juce::MemoryBlock data = readFile(patchFile(processor));

    setParameter(processor, StateIdentifiers::PitchWeight, 0.75f);

    CHECK(processor.loadPatchData(data).isEmpty());

    REQUIRE(waitForLoader(processor));

    settle();

    CHECK_FALSE(hasChanges(processor));
    CHECK(processor.noteMappings.sliceFor(62) == NoteMappings::unmapped);
    CHECK(parameterValue(processor, StateIdentifiers::PitchWeight) == 0.25f);
}

TEST_CASE("a file that is not a Kit-Cat patch is refused with a reason and changes nothing", "[patch]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(60, 2);

    const juce::String text = "not a patch";

    juce::XmlElement newer("KitCatState");

    newer.setAttribute(StateIdentifiers::StateVersion, StateIdentifiers::stateVersion + 1);

    juce::MemoryBlock newerData;

    juce::AudioProcessor::copyXmlToBinary(newer, newerData);

    CHECK(processor.loadPatchData({}).isNotEmpty());
    CHECK(processor.loadPatchData(juce::MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8())) == "This file is not a Kit-Cat patch.");
    CHECK(processor.loadPatchData(newerData).contains("newer version"));

    CHECK(processor.noteMappings.sliceFor(60) == 2);
}

TEST_CASE("a new patch starts from the defaults, with no corpus, no analysis and no mappings", "[patch]")
{
    TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    analyseTone(processor, temporary.folder);

    processor.noteMappings.map(60, 1);
    processor.noteMappings.setLearnEnabled(false);

    processor.clearState();

    settle();

    CHECK(processor.corpusPublisher.published == nullptr);
    CHECK(processor.corpusLoader.savedAnalysis().isEmpty());
    CHECK(processor.settings[StateIdentifiers::CorpusPath].toString().isEmpty());
    CHECK(processor.noteMappings.sliceFor(60) == NoteMappings::unmapped);
    CHECK(processor.noteMappings.isLearnEnabled());
    CHECK(parameterValue(processor, StateIdentifiers::SlicingMode) == 0.0f);

    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer         midiMessages;

    processor.prepareToPlay(44100.0, 512);
    processor.processBlock(buffer, midiMessages);
}

TEST_CASE("two open processors are different untitled patches, and a restored patch another one has open is claimed anew", "[patch]")
{
    KitCatAudioProcessor first;
    KitCatAudioProcessor second;

    CHECK(patchFile(first) != patchFile(second));
    CHECK(patchFile(first).getFileNameWithoutExtension().startsWith("Untitled"));

    juce::MemoryBlock firstState;

    first.getStateInformation(firstState);

    second.setStateInformation(firstState.getData(), static_cast<int>(firstState.getSize()));

    CHECK(patchFile(second) != patchFile(first));
    CHECK(second.patchFiles.patch[StateIdentifiers::PatchName].toString() == patchFile(second).getFileNameWithoutExtension());
}

TEST_CASE("the recent patches list puts the newest first, keeps six and leaves out files that are gone", "[patch]")
{
    TemporaryFolder temporary;

    RecentPatches recent;

    recent.listFile = temporary.folder.getChildFile("Recent Patches.txt");

    std::vector<juce::File> files;

    for (int index = 0; index < RecentPatches::maximumPatchCount + 1; ++index) {
        const juce::File file = temporary.folder.getChildFile("patch" + juce::String(index) + PatchFiles::patchExtension);

        REQUIRE(file.replaceWithText("patch"));

        files.push_back(file);
        recent.record(file);
    }

    juce::Array<juce::File> listed = recent.files();

    REQUIRE(listed.size() == RecentPatches::maximumPatchCount);
    CHECK(listed.getFirst() == files.back());

    REQUIRE(files.back().deleteFile());

    listed = recent.files();

    CHECK(listed.size() == RecentPatches::maximumPatchCount - 1);
    CHECK_FALSE(listed.contains(files.back()));
}

TEST_CASE("the patch save button is enabled only while there are unsaved changes", "[editor][patch]")
{
    HeadlessEditor editor;

    REQUIRE(editor.patchControls != nullptr);
    REQUIRE(editor.editor->getPeer() == nullptr);

    ArsNovaUI::IconButton* save = findButton(*editor.patchControls, "Save the patch");

    REQUIRE(save != nullptr);
    REQUIRE(findButton(*editor.patchControls, "Open a saved patch") != nullptr);

    CHECK_FALSE(save->isEnabled());

    editor.processor.noteMappings.map(60, 0);

    CHECK(pumpMessagesUntil([save] { return save->isEnabled(); }));

    REQUIRE(editor.processor.savePatchFile());

    CHECK(pumpMessagesUntil([save] { return ! save->isEnabled(); }));
}

TEST_CASE("leaving a patch with unsaved changes asks first, and closing the dialog leaves nothing behind and does not leave", "[editor][patch]")
{
    HeadlessEditor editor;

    REQUIRE(editor.patchControls != nullptr);

    int leaveCount = 0;

    editor.patchControls->leavePatch([&leaveCount] { ++leaveCount; });

    CHECK(leaveCount == 1);

    editor.processor.patchFiles.unsavedChanges.setHasChanges(true);

    editor.patchControls->leavePatch([&leaveCount] { ++leaveCount; });

    CHECK(leaveCount == 1);

    juce::Component* const panel = juce::ModalComponentManager::getInstance()->getModalComponent(0);

    REQUIRE(panel != nullptr);

    ArsNovaUI::IconButton* const closeButton = findButton(*panel, "Close");

    REQUIRE(closeButton != nullptr);

    closeButton->onClick();

    CHECK(leaveCount == 1);
    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
}
