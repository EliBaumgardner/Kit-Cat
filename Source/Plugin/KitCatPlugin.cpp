module KitCat.Plugin;

import "Libraries/JuceInterface.h";
import KitCat.Editor;
import KitCat.Processor;
import std;

juce::AudioProcessorEditor* KitCatPlugin::createEditor()
{
    return new KitCatAudioProcessorEditor(*this);
}

bool KitCatPlugin::hasEditor() const
{
    return true;
}

extern "C++"
{
    juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
    {
        return new KitCatPlugin();
    }
}
