export module KitCat.Processor;

/*
    KitCat.Processor is the plugin instance without its editor. KitCatAudioProcessor sits at its
    root over four layers, each a folder: Corpus (analysis and publishing), Document (the saved
    state), Playback (the audio thread) and Channels (the queues to the editor). It imports
    KitCat.Analysis and the JuceProcessor and FluCoMa header units, never the editor.
*/

export import :Exports;
