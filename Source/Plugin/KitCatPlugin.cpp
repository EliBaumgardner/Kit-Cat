module KitCat.Plugin;

import "Libraries/JuceInterface.h";
import KitCat.Editor;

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
