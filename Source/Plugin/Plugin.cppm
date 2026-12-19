export module KitCat.Plugin;

/*
    KitCat.Plugin is the composition root. KitCatPlugin derives from KitCatAudioProcessor and
    creates the editor, so it is the one module that imports both KitCat.Processor and
    KitCat.Editor; createPluginFilter, which JUCE's plugin wrappers call, creates it.
*/

export import :KitCatPlugin;
