export module KitCat.Plugin:KitCatPlugin;

import KitCat.Processor;
import KitCat.Interface;
import std;

/*
    KitCatPlugin is the object the host creates through createPluginFilter: the processor with its
    editor attached. The processor never names the editor, so it builds and links on its own, and
    only this class joins the two. createEditor makes a KitCatAudioProcessorEditor over the
    processor, and hasEditor is true.
*/

export class KitCatPlugin : public KitCatAudioProcessor
{
public:
    juce::AudioProcessorEditor* createEditor () override;
    bool                        hasEditor    () const override;
};
