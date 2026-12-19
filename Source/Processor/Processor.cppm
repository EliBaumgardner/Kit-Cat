export module KitCat.Processor;

/*
    KitCat.Processor is the plugin instance without its editor. KitCatAudioProcessor sits at the
    root of its folder over four layers, each a folder of partitions: Corpus (CorpusLoader runs an
    analysis and CorpusPublisher hands the result to the audio thread), Document (the saved state:
    StateIdentifiers, Parameters, NoteMappings), Playback (the audio thread: LiveInput,
    TargetAnalyser, TargetMatcher, SlicePlayer) and Channels (the FIFOs to the editor:
    CommandFifo, AudioUIBridge). It imports KitCat.Analysis and KitCat.Libraries, never the editor.
*/

export import :AudioUIBridge;
export import :CommandFifo;
export import :CorpusLoader;
export import :CorpusPublisher;
export import :LiveInput;
export import :NoteMappings;
export import :Parameters;
export import :PluginProcessor;
export import :SlicePlayer;
export import :StateIdentifiers;
export import :TargetAnalyser;
export import :TargetMatcher;
