export module KitCat.Plugin:KitCatPlugin;

import "JuceKit/JuceInterface.h";
import KitCat.Processor;
import std;

/*
    KitCatPlugin is the instrument JUCE creates for the host. It inherits playback from
    KitCatAudioProcessor and creates the map and keyboard window when the host asks for it. This
    keeps the processor independent of the editor throughout playback.
*/

export class KitCatPlugin : public KitCatAudioProcessor
{
public:
    juce::AudioProcessorEditor* createEditor () override;
    bool                        hasEditor    () const override;
};
