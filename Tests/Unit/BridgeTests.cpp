#include <catch2/catch_test_macros.hpp>

import "Libraries/JuceProcessor.h";
import KitCat.Processor;
import std;

struct SequencedCommand
{
    int sequence = 0;
    int check    = 0;
};

TEST_CASE("CommandFifo hands commands across threads in order, untorn, and counts what it drops", "[bridge]")
{
    constexpr int commandCount = 200000;

    CommandFifo<SequencedCommand, 64> fifo;

    std::atomic<bool> producing { true };

    int received     = 0;
    int lastSequence = -1;
    int outOfOrder   = 0;
    int torn         = 0;

    std::atomic<int> refused { 0 };

    std::thread producer([&fifo, &producing, &refused] {
        for (int sequence = 0; sequence < commandCount; ++sequence) {
            if (! fifo.push({ sequence, sequence * 3 + 1 })) {
                refused += 1;
            }
        }

        producing.store(false);
    });

    const auto receive = [&](const SequencedCommand& command) {
        if (command.sequence <= lastSequence) {
            outOfOrder += 1;
        }

        if (command.check != command.sequence * 3 + 1) {
            torn += 1;
        }

        lastSequence  = command.sequence;
        received     += 1;
    };

    while (producing.load() || fifo.hasPending()) {
        fifo.drain(receive);
    }

    producer.join();

    fifo.drain(receive);

    CHECK(outOfOrder == 0);
    CHECK(torn == 0);
    CHECK(received > 0);
    CHECK(received + refused.load() == commandCount);
    CHECK(fifo.takeDroppedCount() == refused.load());
    CHECK(fifo.takeDroppedCount() == 0);
}

TEST_CASE("CommandFifo holds exactly its capacity", "[bridge]")
{
    CommandFifo<SequencedCommand, 4> fifo;

    int received = 0;

    for (int sequence = 0; sequence < 4; ++sequence) {
        CHECK(fifo.push({ sequence, 0 }));
    }

    CHECK_FALSE(fifo.push({ 4, 0 }));
    CHECK(fifo.takeDroppedCount() == 1);

    fifo.drain([&received](const SequencedCommand&) { received += 1; });

    CHECK(received == 4);
    CHECK_FALSE(fifo.hasPending());
}
