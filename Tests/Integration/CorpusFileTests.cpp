import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import KitCat.Analysis;
import KitCat.TestSupport;
import std;

/*
    Saving an analysis and loading it again. writeCorpusAudio writes the test corpus's one file to
    a folder and points the corpus at it, and sliceField reaches one field of a slice in the
    saved JSON so a test can damage it.
*/

namespace
{
void writeCorpusAudio(CorpusAnalysis::Result& corpus, const juce::File& folder)
{
    const juce::File audioFile = folder.getChildFile("take.wav");

    REQUIRE(writeWav(audioFile, corpus.fileSamples[0], corpus.sampleRate));

    corpus.source = folder;
    corpus.files.set(0, audioFile);
}

juce::var& sliceField(juce::var& json, int slice, const char* field)
{
    return *json["slices"].getArray()->getReference(slice).getDynamicObject()->getProperties().getVarPointer(field);
}
}

TEST_CASE("a saved analysis loads again after its corpus folder has been moved", "[corpus]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File original  = temporary.folder.getChildFile("Recorded");
    const juce::File moved     = temporary.folder.getChildFile("Elsewhere").getChildFile("Recorded");
    CorpusAnalysis::Result corpus = makeTestCorpus(20, 13);
    CorpusAnalysis::Result loaded;

    const CorpusAnalysis analysis;

    REQUIRE(original.createDirectory());
    REQUIRE(moved.getParentDirectory().createDirectory());

    writeCorpusAudio(corpus, original);

    REQUIRE(CorpusAnalysis::save(corpus, original.getChildFile("analysis.json")).isEmpty());
    REQUIRE(original.moveFileTo(moved));

    loaded = analysis.load(moved.getChildFile("analysis.json"));

    CHECK(loaded.error.isEmpty());
    CHECK(loaded.slices.size() == corpus.slices.size());
    CHECK(loaded.source == moved);
    CHECK(loaded.files[0] == moved.getChildFile("take.wav"));
}

TEST_CASE("an audio file with no samples gives no slices", "[corpus]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File audioFile = temporary.folder.getChildFile("empty.wav");

    const SliceAnalysis slicing;

    juce::WavAudioFormat wav;

    SliceAnalysis::Result result;

    std::unique_ptr<juce::OutputStream>      stream = std::make_unique<juce::FileOutputStream>(audioFile);
    std::unique_ptr<juce::AudioFormatWriter> writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(slicing.sampleRate).withNumChannels(1).withBitsPerSample(32));

    REQUIRE(writer != nullptr);

    writer.reset();

    result = slicing.analyse(audioFile, [] { return false; });

    CHECK(result.error.isEmpty());
    CHECK(result.slices.empty());
}

TEST_CASE("a saved analysis that names another corpus rate, an infinite value or too few slices is refused", "[corpus]")
{
    JuceKit::TemporaryFolder temporary;

    CorpusAnalysis::Result corpus = makeTestCorpus(20, 13);

    const CorpusAnalysis analysis;

    writeCorpusAudio(corpus, temporary.folder);

    REQUIRE(analysis.fromJson(CorpusAnalysis::toJson(corpus, temporary.folder), temporary.folder).error.isEmpty());

    juce::var otherRate = CorpusAnalysis::toJson(corpus, temporary.folder);
    juce::var infinite  = CorpusAnalysis::toJson(corpus, temporary.folder);
    juce::var outside   = CorpusAnalysis::toJson(corpus, temporary.folder);
    juce::var tooFew    = CorpusAnalysis::toJson(corpus, temporary.folder);
    juce::var badFile   = CorpusAnalysis::toJson(corpus, temporary.folder);

    otherRate.getDynamicObject()->setProperty("sampleRate", 48000.0);
    sliceField(infinite, 3, "x") = std::numeric_limits<double>::infinity();
    sliceField(outside, 3, "end") = 1.0e12;
    sliceField(badFile, 3, "file") = 4;
    tooFew["slices"].getArray()->removeRange(CorpusAnalysis::minimumSliceCount - 1, 100);

    CHECK(analysis.fromJson(otherRate, temporary.folder).error.isNotEmpty());
    CHECK(analysis.fromJson(infinite, temporary.folder).error.isNotEmpty());
    CHECK(analysis.fromJson(outside, temporary.folder).error.isNotEmpty());
    CHECK(analysis.fromJson(tooFew, temporary.folder).error.isNotEmpty());
    CHECK(analysis.fromJson(badFile, temporary.folder).error.isNotEmpty());
    CHECK(analysis.fromJson(juce::var("not an analysis"), temporary.folder).error.isNotEmpty());
}

TEST_CASE("a damaged analysis file is refused with an error rather than a crash", "[corpus]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File broken = temporary.folder.getChildFile("broken.json");

    REQUIRE(broken.replaceWithText("{ \"version\": 1, \"slices\": [ { \"x\": 1e999 "));

    CHECK(CorpusAnalysis().load(broken).error.isNotEmpty());
    CHECK(CorpusAnalysis().load(temporary.folder.getChildFile("missing.json")).error.isNotEmpty());
}

TEST_CASE("the folder scan skips hidden and resource-fork files, and analysis skips a file it cannot read", "[corpus]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File good = temporary.folder.getChildFile("good.wav");

    REQUIRE(writeWav(good, makeSine(440.0, 44100.0, 4410), 44100.0));
    REQUIRE(temporary.folder.getChildFile("._good.wav").replaceWithText("resource fork"));
    REQUIRE(temporary.folder.getChildFile(".hidden.wav").replaceWithText("hidden"));
    REQUIRE(temporary.folder.getChildFile("broken.wav").replaceWithText("not audio"));

    const CorpusAnalysis analysis;

    const juce::Array<juce::File> found = analysis.findAudioFiles(temporary.folder);

    REQUIRE(found.size() == 2);
    CHECK(found[0].getFileName() == "broken.wav");
    CHECK(found[1].getFileName() == "good.wav");

    const CorpusAnalysis::Result result = analysis.analyse(temporary.folder);

    REQUIRE(result.skippedFiles.size() == 1);
    CHECK(result.skippedFiles[0].getFileName() == "broken.wav");
}

TEST_CASE("an analysis with settings out of range is refused before any file is read", "[corpus]")
{
    JuceKit::TemporaryFolder temporary;

    CorpusAnalysis analysis;

    analysis.slicing.coefficientCount = 100;

    CHECK(analysis.analyse(temporary.folder).error.isNotEmpty());
}
