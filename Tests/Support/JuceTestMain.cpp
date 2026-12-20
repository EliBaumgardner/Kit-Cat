#include <catch2/catch_session.hpp>

#include <juce_events/juce_events.h>

import KitCat.Processor;
import KitCat.Libraries;
import std;

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    const juce::File storage = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("KitCatTests-" + juce::Uuid().toString());

    PatchFiles::musicFolder        = storage.getChildFile("Music");
    PatchFiles::applicationSupport = storage.getChildFile("Application Support");

    const int result = Catch::Session().run(argc, argv);

    (void) storage.deleteRecursively();

    return result;
}
