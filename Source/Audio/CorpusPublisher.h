#pragma once

#include "Analysis/CorpusAnalysis.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

/*
    The holder of the corpus the audio thread plays from: the shared_ptr the message thread keeps
    (published), and an atomic pointer to the same CorpusAnalysis::Result that the audio thread
    reads without a lock. Through it a new analysis replaces the corpus while audio plays, and the
    audio thread never frees one.

    publish, on the message thread, stamps the new corpus with the next generation number, makes it
    current and lets go of the old one. beginBlock and endBlock each add one to blockEpoch, so the
    count is odd while a block runs, and beginBlock returns the corpus the block uses to its end;
    BlockScope calls both around one processBlock. A corpus replaced while the count is even is
    held by no block and is freed at once. One replaced while it is odd waits in retiredCorpora
    until collectRetired, called on the message thread, finds the count has moved past it;
    collectRetired returns whether any is still waiting. Both sides use seq_cst, which rules out a
    block loading the old pointer after publish read an even count. A BlockScope cannot be copied,
    since a copy would end a block it never began.

    KitCatAudioProcessor owns it. CorpusLoader publishes each finished analysis and calls
    collectRetired from its timer while one waits, the editor hands published() to CorpusMap, and
    SlicePlayer::beginBlock empties its slots when the generation changes.
*/

class CorpusPublisher
{
public:
    [[nodiscard]] const CorpusAnalysis::Result* beginBlock () noexcept;

    void endBlock () noexcept;
    void publish  (std::shared_ptr<CorpusAnalysis::Result> corpus);

    [[nodiscard]] bool collectRetired ();

    [[nodiscard]] const std::shared_ptr<const CorpusAnalysis::Result>& published () const noexcept { return publishedCorpus; }

    struct BlockScope
    {
        explicit BlockScope(CorpusPublisher& publisher) noexcept;
        ~BlockScope();

        JUCE_DECLARE_NON_COPYABLE (BlockScope)

        CorpusPublisher& publisher;

        const CorpusAnalysis::Result* corpus;
    };

private:
    struct RetiredCorpus
    {
        std::shared_ptr<const CorpusAnalysis::Result> corpus;

        std::uint64_t retiredAtEpoch = 0;
    };

    std::shared_ptr<const CorpusAnalysis::Result> publishedCorpus;

    std::atomic<const CorpusAnalysis::Result*> currentCorpus { nullptr };
    std::atomic<std::uint64_t>                 blockEpoch { 0 };

    std::vector<RetiredCorpus> retiredCorpora;

    std::uint64_t corpusGeneration = 0;
};
