export module KitCat.Processor;

/*
    KitCat.Processor is the plugin instance without its editor. KitCatAudioProcessor sits at its
    root over four layers, each a folder: Corpus (analysis and publishing), Document (the saved
    state), Playback (the audio thread) and Channels (the queues to the editor). It imports
    KitCat.Analysis and KitCat.Libraries, never the editor.
*/

export import :AudioUIBridge;
export import :CommandFifo;
export import :CorpusLoader;
export import :CorpusPublisher;
export import :LiveInput;
export import :NoteMappings;
export import :Parameters;
export import :PatchFiles;
export import :PluginProcessor;
export import :RecentPatches;
export import :SlicePlayer;
export import :StateIdentifiers;
export import :TargetAnalyser;
export import :TargetMatcher;
export import :UnsavedChanges;
