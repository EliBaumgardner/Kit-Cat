#include "Analysis/CorpusAnalysis.h"

#include <iostream>

/*
    KitCatProbe: runs CorpusAnalysis on the file or folder named on the command line and prints
    one line per slice (its file, its start in seconds and its map position), so the analysis can
    be checked without the plugin. Exit status 1 is a usage error and 2 a failed analysis.
*/

namespace
{
juce::String summarise(const CorpusAnalysis::Result& result)
{
    juce::String text;

    if (result.error.isNotEmpty()) {
        return result.error + "\n";
    }

    text << static_cast<int>(result.slices.size()) << " slices from " << result.files.size() << " files at " << result.sampleRate << " Hz\n";

    for (const juce::File& skipped : result.skippedFiles) {
        text << "  skipped " << skipped.getFullPathName() << "\n";
    }

    for (const CorpusAnalysis::Slice& slice : result.slices) {
        const double startSeconds = static_cast<double>(slice.sound.startSample) / result.sampleRate;

        text << "  " << result.files[slice.fileIndex].getFileName() << " " << juce::String(startSeconds, 3) << " s  map " << juce::String(slice.position.x, 3) << " "
             << juce::String(slice.position.y, 3) << "\n";
    }

    return text;
}
}

int main(int argumentCount, char* arguments[])
{
    CorpusAnalysis analysis;

    if (argumentCount < 2) {
        std::cout << "usage: KitCatProbe <audio file or folder>\n";
        return 1;
    }

    const CorpusAnalysis::Result result = analysis.analyse(juce::File::getCurrentWorkingDirectory().getChildFile(arguments[1]));

    std::cout << summarise(result);

    return result.error.isNotEmpty() ? 2 : 0;
}
