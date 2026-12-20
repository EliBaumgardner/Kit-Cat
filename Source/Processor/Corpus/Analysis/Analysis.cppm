export module KitCat.Analysis;

/*
    KitCat.Analysis turns audio files into a corpus. SliceAnalysis slices each file and describes
    each slice with FluCoMa, MapLayout lays the slices out on a 2D map, and CorpusIndex builds the
    index live matching searches. CorpusAnalysis runs the whole analysis and saves and loads it.

    The analysis runs on a worker thread, never on the audio thread. KitCat.Analysis imports no
    other Kit-Cat module, so KitCatProbe can run it on its own.
*/

export import :Exports;
