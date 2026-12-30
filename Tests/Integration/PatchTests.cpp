import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import KitCat.Analysis;
import KitCat.Processor;
import KitCat.Editor;
import KitCat.Plugin;
import KitCat.TestSupport;
import std;

/*
    PatchTests checks what the user keeps when saving, reopening or leaving a Kit-Cat patch. Opening
    the file in another processor exposes settings or assignments that survived only in memory. The
    editor tests check that cancelling a switch protects unsaved work.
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

    REQUIRE(JuceKit::MessageLoop::pumpUntil([&processor] { return processor.corpusLoader.state == CorpusLoader::AnalysisState::Idle; }));
    INFO(processor.corpusLoader.statusText);
    REQUIRE(processor.corpusPublisher.published != nullptr);
}

void settle()
{
    const juce::uint32 end = juce::Time::getMillisecondCounter() + 300;

    (void) JuceKit::MessageLoop::pumpUntil([end] { return juce::Time::getMillisecondCounter() >= end; });
}

bool waitForLoader(KitCatAudioProcessor& processor)
{
    return JuceKit::MessageLoop::pumpUntil([&processor] { return processor.corpusLoader.state == CorpusLoader::AnalysisState::Idle; });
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
    return juce::File(processor.patchFiles.patch[JuceKit::PatchIdentifiers::PatchFile].toString());
}

KitUI::IconButton* findButton(juce::Component& parent, const juce::String& tooltip)
{
    return KitUI::findComponent<KitUI::IconButton>(parent, [&tooltip](KitUI::IconButton& button) { return button.getTooltip() == tooltip; });
}

struct HeadlessEditor
{
    HeadlessEditor()
    {
        editor.reset(processor.createEditorAndMakeActive());

        if (editor != nullptr) {
            patchControls = KitUI::findComponent<KitUI::PatchControls>(*editor);
        }
    }

    ~HeadlessEditor()
    {
        processor.editorBeingDeleted(editor.get());

        editor.reset();
    }

    KitCatPlugin processor;

    std::unique_ptr<juce::AudioProcessorEditor> editor;

    KitUI::PatchControls* patchControls = nullptr;
};
}

TEST_CASE("a saved patch holds the analysis, the note mappings and the settings, and another processor opens all three", "[patch]")
{
    JuceKit::TemporaryFolder temporary;

    KitCatAudioProcessor saved;

    analyseTone(saved, temporary.folder);

    saved.noteMappings.map(60, 3);
    saved.noteMappings.setLearnEnabled(false);

    setParameter(saved, StateIdentifiers::FadeMilliseconds, 25.0f);

    REQUIRE(saved.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    const juce::File file = patchFile(saved);

    CHECK(file.existsAsFile());
    CHECK(file.getParentDirectory() == saved.patchFiles.patchFolder);
    CHECK(file.hasFileExtension(saved.patchFiles.patchExtension));

    KitCatAudioProcessor opened;

    CHECK(opened.loadPatchData(readFile(file), file).isEmpty());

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
    JuceKit::TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    CHECK_FALSE(hasChanges(processor));

    analyseTone(processor, temporary.folder);

    CHECK(hasChanges(processor));

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    CHECK_FALSE(hasChanges(processor));

    setParameter(processor, StateIdentifiers::PitchWeight, 0.25f);

    CHECK(JuceKit::MessageLoop::pumpUntil([&processor] { return hasChanges(processor); }));

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    processor.noteMappings.map(62, 1);

    CHECK(hasChanges(processor));

    const juce::File file = patchFile(processor);

    const juce::MemoryBlock data = readFile(file);

    setParameter(processor, StateIdentifiers::PitchWeight, 0.75f);

    CHECK(processor.loadPatchData(data, file).isEmpty());

    REQUIRE(waitForLoader(processor));

    settle();

    CHECK_FALSE(hasChanges(processor));
    CHECK(processor.noteMappings.sliceFor(62) == NoteMappings::unmapped);
    CHECK(parameterValue(processor, StateIdentifiers::PitchWeight) == 0.25f);
}

TEST_CASE("a patch restored from a song saves over its own file, and reports a file that holds other contents until told to replace it", "[patch]")
{
    JuceKit::TemporaryFolder temporary;

    juce::MemoryBlock songState;

    juce::File file;

    {
        KitCatAudioProcessor saved;

        analyseTone(saved, temporary.folder);

        REQUIRE(saved.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

        file = patchFile(saved);

        saved.getStateInformation(songState);
    }

    const int songStateSize = static_cast<int>(songState.getSize());

    KitCatAudioProcessor restored;

    restored.setStateInformation(songState.getData(), songStateSize);

    REQUIRE(waitForLoader(restored));

    settle();

    CHECK(patchFile(restored) == file);
    CHECK_FALSE(hasChanges(restored));
    CHECK(restored.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    REQUIRE(file.replaceWithText("another patch's contents"));

    CHECK(restored.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::ChangedOnDisk);
    CHECK(file.loadFileAsString() == "another patch's contents");
    CHECK(restored.savePatchFile(JuceKit::PatchFiles::Replacing::AnyVersion) == JuceKit::PatchFiles::WriteResult::Written);
}

TEST_CASE("a file that is not a Kit-Cat patch is refused with a reason and changes nothing", "[patch]")
{
    KitCatAudioProcessor processor;

    processor.noteMappings.map(60, 2);

    const juce::String text = "not a patch";

    const juce::File file = patchFile(processor);

    juce::XmlElement newer("KitCatState");

    newer.setAttribute(StateIdentifiers::StateVersion, StateIdentifiers::stateVersion + 1);

    juce::MemoryBlock newerData;

    juce::AudioProcessor::copyXmlToBinary(newer, newerData);

    CHECK(processor.loadPatchData({}, file).isNotEmpty());
    CHECK(processor.loadPatchData(juce::MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8()), file) == "This file is not a Kit-Cat patch.");
    CHECK(processor.loadPatchData(newerData, file).contains("newer version"));

    CHECK(processor.noteMappings.sliceFor(60) == 2);
}

TEST_CASE("a new patch starts from the defaults, with no corpus, no analysis and no mappings", "[patch]")
{
    JuceKit::TemporaryFolder temporary;

    KitCatAudioProcessor processor;

    analyseTone(processor, temporary.folder);

    processor.noteMappings.map(60, 1);
    processor.noteMappings.setLearnEnabled(false);

    processor.clearState();

    settle();

    CHECK(processor.corpusPublisher.published == nullptr);
    CHECK(processor.corpusLoader.savedAnalysis.isEmpty());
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
    CHECK(second.patchFiles.patch[JuceKit::PatchIdentifiers::PatchName].toString() == patchFile(second).getFileNameWithoutExtension());
}

TEST_CASE("the recent patches list puts the newest first, keeps six and leaves out files that are gone", "[patch]")
{
    JuceKit::TemporaryFolder temporary;

    JuceKit::RecentPatches recent;

    recent.listFile = temporary.folder.getChildFile("Recent Patches.txt");

    std::vector<juce::File> files;

    for (int index = 0; index < JuceKit::RecentPatches::maximumPatchCount + 1; ++index) {
        const juce::File file = temporary.folder.getChildFile("patch" + juce::String(index) + ".kitcat");

        REQUIRE(file.replaceWithText("patch"));

        files.push_back(file);
        recent.record(file);
    }

    juce::Array<juce::File> listed = recent.files();

    REQUIRE(listed.size() == JuceKit::RecentPatches::maximumPatchCount);
    CHECK(listed.getFirst() == files.back());

    REQUIRE(files.back().deleteFile());

    listed = recent.files();

    CHECK(listed.size() == JuceKit::RecentPatches::maximumPatchCount - 1);
    CHECK_FALSE(listed.contains(files.back()));
}

TEST_CASE("the patch save button is enabled only while there are unsaved changes", "[editor][patch]")
{
    HeadlessEditor editor;

    REQUIRE(editor.patchControls != nullptr);
    REQUIRE(editor.editor->getPeer() == nullptr);

    KitUI::IconButton* save = findButton(*editor.patchControls, "Save the patch");

    REQUIRE(save != nullptr);
    REQUIRE(findButton(*editor.patchControls, "Open a saved patch") != nullptr);

    CHECK_FALSE(save->isEnabled());

    editor.processor.noteMappings.map(60, 0);

    CHECK(JuceKit::MessageLoop::pumpUntil([save] { return save->isEnabled(); }));

    REQUIRE(editor.processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    CHECK(JuceKit::MessageLoop::pumpUntil([save] { return ! save->isEnabled(); }));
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

    KitUI::IconButton* const closeButton = findButton(*panel, "Close");

    REQUIRE(closeButton != nullptr);

    closeButton->onClick();

    CHECK(leaveCount == 1);
    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
}
