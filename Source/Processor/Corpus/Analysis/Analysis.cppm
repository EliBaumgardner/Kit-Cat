export module KitCat.Analysis;

/*
    KitCat.Analysis turns audio files into a corpus: it slices each file and describes each slice
    with FluCoMa (SliceAnalysis, FrameAnalyser, LowPassFilter), lays the slices out on a 2D map
    (MapLayout), and builds the matching index (CorpusIndex, with its templates in
    CorpusIndexSearch); CorpusAnalysis runs the whole analysis and saves and loads it. It runs on
    a worker thread and never on the audio thread, which reads only a finished corpus. It imports
    KitCat.Libraries and no other Kit-Cat module.
*/

export import :CorpusAnalysis;
export import :CorpusIndex;
export import :CorpusIndexSearch;
export import :FrameAnalyser;
export import :LowPassFilter;
export import :MapLayout;
export import :SliceAnalysis;
