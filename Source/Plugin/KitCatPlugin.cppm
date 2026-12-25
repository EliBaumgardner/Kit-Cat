export module KitCat.Plugin:KitCatPlugin;

import "JuceKit/JuceInterface.h";
import KitCat.Processor;
import std;

/*
    KitCatPlugin is the instrument a music application loads. It adds createEditor to the audio
    processor so the application can open the map and keyboard. Keeping window creation here lets
    tests run the processor and check its sound without creating a window.
*/

export class KitCatPlugin : public KitCatAudioProcessor
{
public:
    juce::AudioProcessorEditor* createEditor () override;
    bool                        hasEditor    () const override;
};
