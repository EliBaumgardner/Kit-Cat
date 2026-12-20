module;

#include "Libraries/JuceMacros.h"

export module KitCat.Processor:CorpusPublisher;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

/*
    CorpusPublisher hands each finished corpus to the audio thread, so a new analysis can replace
    the corpus while audio plays without the audio thread ever freeing one. The message thread keeps
    published, a shared_ptr, and the audio thread reads the same CorpusAnalysis::Result through an
    atomic pointer.

    processBlock holds a BlockScope, which makes blockEpoch odd while the block runs. publish frees
    the outgoing corpus at once when the epoch is even, and otherwise parks it in retiredCorpora.
    collectRetired, on the message thread, frees each parked corpus once the block that could read
    it has ended. CorpusLoader calls it after each publish and from a timer while a corpus is
    parked.

    Each published corpus gets a new generation, which tells SlicePlayer and TargetMatcher to forget
    the one before.

    withdraw takes the corpus away, as for a new patch, retiring it the same way; the audio thread
    then reads none, which SlicePlayer takes as a generation of its own.
*/

export class CorpusPublisher
{
public:
    [[nodiscard]] const CorpusAnalysis::Result* beginBlock () noexcept;

    void endBlock () noexcept;
    void publish  (std::shared_ptr<CorpusAnalysis::Result> corpus);
    void withdraw ();

    [[nodiscard]] bool collectRetired ();

    struct BlockScope
    {
        explicit BlockScope(CorpusPublisher& publisher) noexcept;
        ~BlockScope();

        JUCE_DECLARE_NON_COPYABLE (BlockScope)

        CorpusPublisher& publisher;

        const CorpusAnalysis::Result* corpus;
    };

    std::shared_ptr<const CorpusAnalysis::Result> published;

private:
    struct RetiredCorpus
    {
        std::shared_ptr<const CorpusAnalysis::Result> corpus;

        std::uint64_t retiredAtEpoch = 0;
    };

    std::atomic<const CorpusAnalysis::Result*> currentCorpus { nullptr };
    std::atomic<std::uint64_t>                 blockEpoch { 0 };

    std::vector<RetiredCorpus> retiredCorpora;

    std::uint64_t corpusGeneration = 0;
};
