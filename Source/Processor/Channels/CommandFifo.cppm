export module KitCat.Processor:CommandFifo;

import "Libraries/JuceProcessor.h";
import std;

/*
    CommandFifo passes plain structs from one thread to another in the order they were pushed. Each
    queue has one writer and one reader, and every message between the audio thread and the others
    crosses through one. SlicePlayer receives its Commands through a CommandFifo, and AudioUIBridge
    holds one for each kind of message to the editor.

    When the queue is full, push drops the command, counts it and returns false, so the writer never
    waits. takeDroppedCount lets the reader find out that something was lost. The queue holds
    exactly Capacity commands.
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
