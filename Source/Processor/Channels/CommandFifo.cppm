export module KitCat.Processor:CommandFifo;

import KitCat.Libraries;
import std;

/*
    A queue of Capacity plain structs with one thread writing and one reading, which is how every
    message crosses between the audio thread and the others. push copies a command in and returns
    true, or, when the queue is full, drops it, counts it in droppedCount and returns false, so the
    writer never waits. drain hands every waiting command, oldest first, to the function it is
    given; takeDroppedCount reads and clears the count of dropped commands, so the reader can say
    something was lost. juce::AbstractFifo keeps one slot free, so it is made one larger than
    Capacity, and the queue holds Capacity commands.

    SlicePlayer queues its Commands in one, and AudioUIBridge holds one per kind of message to the
    editor.
*/

export template <typename Command, int Capacity>
class CommandFifo
{
public:
    static_assert(Capacity > 0);

    bool push (const Command& command) noexcept
    {
        const juce::AbstractFifo::ScopedWrite scope = fifo.write(1);

        if (scope.blockSize1 > 0) {
            buffer[static_cast<std::size_t>(scope.startIndex1)] = command;
            return true;
        }

        droppedCount.fetch_add(1, std::memory_order_relaxed);

        return false;
    }

    template <std::invocable<const Command&> ApplyCommand>
    void drain (ApplyCommand&& apply)
    {
        const juce::AbstractFifo::ScopedRead scope = fifo.read(fifo.getNumReady());

        for (int index = 0; index < scope.blockSize1; ++index) {
            apply(buffer[static_cast<std::size_t>(scope.startIndex1 + index)]);
        }

        for (int index = 0; index < scope.blockSize2; ++index) {
            apply(buffer[static_cast<std::size_t>(scope.startIndex2 + index)]);
        }
    }

    [[nodiscard]] bool hasPending () const noexcept { return fifo.getNumReady() > 0; }

    [[nodiscard]] int takeDroppedCount () noexcept { return droppedCount.exchange(0, std::memory_order_relaxed); }

    static constexpr int capacity = Capacity;

private:
    juce::AbstractFifo fifo { Capacity + 1 };

    std::array<Command, Capacity + 1> buffer {};

    std::atomic<int> droppedCount { 0 };
};
