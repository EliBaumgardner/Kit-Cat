module KitCat.Processor;

import "Libraries/JuceProcessor.h";
import std;

juce::File PatchFiles::musicFolder        = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
juce::File PatchFiles::applicationSupport = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support");

juce::CriticalSection PatchFiles::claimLock;

std::map<const PatchFiles*, juce::File> PatchFiles::destinations;

PatchFiles::PatchFiles()
{
    patch.addListener(this);

    recentPatches.listFile = applicationSupport.getChildFile(JucePlugin_Name).getChildFile("Recent Patches.txt");

    startUntitledPatch();
}

PatchFiles::~PatchFiles()
{
    patch.removeListener(this);

    const juce::ScopedLock lock(claimLock);

    destinations.erase(this);
}

juce::File PatchFiles::claimUntitledPatch() const
{
    const juce::String untitledName = "Untitled";
    int untitledNumber = 1;

    juce::File untitledPatch = patchFolder.getChildFile(untitledName).withFileExtension(patchExtension);

    const juce::ScopedLock lock(claimLock);

    const auto taken = [this, &untitledPatch](const auto& destination) {
        return destination.first != this && destination.second == untitledPatch;
    };

    while (untitledPatch.exists() || std::ranges::any_of(destinations, taken)) {
        ++untitledNumber;

        const juce::String numberedName = untitledName + " (" + juce::String(untitledNumber) + ")";
        untitledPatch = patchFolder.getChildFile(numberedName).withFileExtension(patchExtension);
    }

    destinations[this] = untitledPatch;

    return untitledPatch;
}

void PatchFiles::restore(const juce::ValueTree& restoredPatch)
{
    const juce::String path = restoredPatch.getProperty(StateIdentifiers::PatchFile).toString();

    juce::File destination;

    if (juce::File::isAbsolutePath(path)) {
        destination = juce::File(path);
    }

    const juce::ScopedLock lock(claimLock);

    const auto taken = [this, &destination](const auto& entry) {
        return entry.first != this && entry.second == destination;
    };

    if (destination.getParentDirectory() != patchFolder || ! destination.hasFileExtension(patchExtension)
        || destination.isSymbolicLink() || patchFolder.isSymbolicLink() || std::ranges::any_of(destinations, taken)) {
        destination = claimUntitledPatch();
    }

    patch.setProperty(StateIdentifiers::PatchFile, destination.getFullPathName(), nullptr);
    patch.setProperty(StateIdentifiers::PatchName, destination.getFileNameWithoutExtension(), nullptr);
}

void PatchFiles::startUntitledPatch()
{
    const juce::File untitledPatch = claimUntitledPatch();

    patchFolder.createDirectory();

    patch.setProperty(StateIdentifiers::PatchName, untitledPatch.getFileNameWithoutExtension(), nullptr);
    patch.setProperty(StateIdentifiers::PatchFile, untitledPatch.getFullPathName(), nullptr);
}

void PatchFiles::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property != StateIdentifiers::PatchFile) {
        return;
    }

    const juce::String path = tree.getProperty(property).toString();

    const juce::ScopedLock lock(claimLock);

    destinations[this] = juce::File(path);
}
