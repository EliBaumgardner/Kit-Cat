export module KitCat.Editor;

/*
    KitCat.Editor is the plugin's window: KitCatAudioProcessorEditor, the mapping rules it applies
    (MappingSession) and its views (CorpusBar with its PatchControls, ParameterPanel with its
    SectionBar, CorpusMap, KeyboardBar). It imports KitCat.Processor and KitCat.Interface; nothing below it imports it.
*/

export import :CorpusBar;
export import :CorpusMap;
export import :KeyboardBar;
export import :MappingSession;
export import :ParameterPanel;
export import :PatchControls;
export import :PluginEditor;
export import :SectionBar;
