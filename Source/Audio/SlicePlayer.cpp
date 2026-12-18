#include "Audio/SlicePlayer.h"

#include <algorithm>
#include <cmath>

void SlicePlayer::prepare(double sampleRate)
{
    jassert(sampleRate > 0.0);

    hostSampleRate = sampleRate > 0.0 ? sampleRate : SliceAnalysis::sampleRate;

    slots.fill({});
    releaseSlots.fill({});

    for (int index = 0; index <= hannTableSize; ++index) {
        hannTable[static_cast<size_t>(index)] = static_cast<float>(0.5 * (1.0 - std::cos(2.0 * juce::MathConstants<double>::pi * index / hannTableSize)));
    }
}

bool SlicePlayer::push(Command command) noexcept
{
    return commands.push(command);
}

void SlicePlayer::beginBlock(juce::AudioBuffer<float>& buffer, const CorpusAnalysis::Result* blockCorpus, double fadeSeconds, double lengthSeconds) noexcept
{
    const std::uint64_t generation = blockCorpus != nullptr ? blockCorpus->generation : 0;

    if (generation != playingGeneration) {
        slots.fill({});
        releaseSlots.fill({});

        playingGeneration = generation;
    }

    output       = &buffer;
    corpus       = blockCorpus;
    renderedUpTo = 0;
    fadeSamples  = std::max(minimumFadeSamples, fadeSeconds * hostSampleRate);
    speed        = SliceAnalysis::sampleRate / hostSampleRate;

    lengthCorpusSamples = std::max(0.0, lengthSeconds) * SliceAnalysis::sampleRate;

    takeCommands();
}

void SlicePlayer::start(SlotKind kind, int sliceIndex, float gain, int sampleInBlock) noexcept
{
    if (output == nullptr || corpus == nullptr || sliceIndex < 0 || sliceIndex >= static_cast<int>(corpus->slices.size())) {
        return;
    }

    renderTo(std::clamp(sampleInBlock, renderedUpTo, output->getNumSamples()));

    const CorpusAnalysis::Slice& slice = corpus->slices[static_cast<size_t>(sliceIndex)];

    const double endPosition = spanEnd(slice);
    const size_t chosen      = chooseSlot(kind);

    if (slots[chosen].state != SlotState::Idle) {
        release(slots[chosen]);
    }

    slots[chosen] = { .state       = SlotState::Playing,
                      .kind        = kind,
                      .fileIndex   = slice.fileIndex,
                      .position    = static_cast<double>(slice.sound.startSample),
                      .endPosition = endPosition,
                      .grainLength = std::max(1.0, (endPosition - static_cast<double>(slice.sound.startSample)) / speed),
                      .targetGain  = gain };
}

void SlicePlayer::endBlock() noexcept
{
    if (output != nullptr) {
        renderTo(output->getNumSamples());
    }

    output = nullptr;
    corpus = nullptr;
}

int SlicePlayer::playingCount(SlotKind kind) const noexcept
{
    return static_cast<int>(std::count_if(slots.begin(), slots.end(), [kind](const Slot& slot) { return slot.state != SlotState::Idle && slot.kind == kind; }));
}

void SlicePlayer::takeCommands() noexcept
{
    commands.drain([this](const Command& command) {
        for (Slot& slot : slots) {
            if (slot.kind == SlotKind::Slice && slot.state == SlotState::Playing) {
                slot.state    = SlotState::FadingOut;
                slot.fadeStep = static_cast<float>(1.0 / fadeSamples);
            }
        }

        if (command.kind == CommandKind::Play) {
            start(SlotKind::Slice, command.sliceIndex, 1.0f, 0);
        }
    });
}

size_t SlicePlayer::chooseSlot(SlotKind kind) const noexcept
{
    size_t chosen = 0;

    for (size_t index = 0; index < slots.size(); ++index) {
        const Slot& candidate = slots[index];
        const Slot& current   = slots[chosen];

        const bool candidateMatches = candidate.kind == kind;
        const bool currentMatches   = current.kind == kind;
        const bool sameStanding     = candidateMatches == currentMatches;

        bool takesOver = candidateMatches && ! currentMatches;

        if (candidate.state == SlotState::Idle) {
            return index;
        }

        // Among slots of the same standing a grain takes the oldest, a slice the quietest.
        if (sameStanding && candidate.kind == SlotKind::Grain) {
            takesOver = candidate.elapsedSamples > current.elapsedSamples;
        }

        if (sameStanding && candidate.kind == SlotKind::Slice) {
            takesOver = candidate.fadeGain < current.fadeGain;
        }

        if (takesOver) {
            chosen = index;
        }
    }

    return chosen;
}

void SlicePlayer::release(const Slot& slot) noexcept
{
    const float takeoverStep = static_cast<float>(1.0 / std::max(minimumFadeSamples, takeoverFadeSeconds * hostSampleRate));

    auto quietest = std::min_element(releaseSlots.begin(), releaseSlots.end(), [](const Slot& a, const Slot& b) {
        const float aGain = a.state == SlotState::Idle ? -1.0f : a.fadeGain;
        const float bGain = b.state == SlotState::Idle ? -1.0f : b.fadeGain;

        return aGain < bGain;
    });

    *quietest          = slot;
    quietest->state    = SlotState::FadingOut;
    quietest->fadeStep = std::max(slot.fadeStep, takeoverStep);
}

double SlicePlayer::spanEnd(const CorpusAnalysis::Slice& slice) const noexcept
{
    const double fileEnd = static_cast<double>(corpus->fileSamples[static_cast<size_t>(slice.fileIndex)].size());

    if (lengthCorpusSamples > 0.0) {
        return std::min(static_cast<double>(slice.sound.startSample) + lengthCorpusSamples, fileEnd);
    }

    return static_cast<double>(slice.sound.endSample);
}

void SlicePlayer::renderTo(int endSample) noexcept
{
    for (int first = renderedUpTo; first < endSample; first += chunkSize) {
        renderChunk(first, std::min(first + chunkSize, endSample));
    }

    renderedUpTo = std::max(renderedUpTo, endSample);
}

void SlicePlayer::renderChunk(int firstSample, int endSample) noexcept
{
    const int length = endSample - firstSample;

    for (int channel = 0; channel < output->getNumChannels(); ++channel) {
        output->clear(channel, firstSample, length);
    }

    if (corpus == nullptr) {
        return;
    }

    // The grains' windows summed sample by sample; where they pass 1, each grain is divided by the sum.
    std::fill_n(grainScale.begin(), length, 0.0f);

    for (const std::array<Slot, slotCount>* pool : { &slots, &releaseSlots }) {
        for (const Slot& slot : *pool) {
            if (slot.state == SlotState::Idle || slot.kind != SlotKind::Grain) {
                continue;
            }

            for (int offset = 0; offset < length && slot.elapsedSamples + offset < slot.grainLength; ++offset) {
                grainScale[static_cast<size_t>(offset)] += windowAt(slot.elapsedSamples + offset, slot.grainLength);
            }
        }
    }

    for (int offset = 0; offset < length; ++offset) {
        grainScale[static_cast<size_t>(offset)] = 1.0f / std::max(1.0f, grainScale[static_cast<size_t>(offset)]);
    }

    for (Slot& slot : slots) {
        if (slot.state != SlotState::Idle) {
            renderSlot(slot, firstSample, endSample);
        }
    }

    for (Slot& slot : releaseSlots) {
        if (slot.state != SlotState::Idle) {
            renderSlot(slot, firstSample, endSample);
        }
    }
}

float SlicePlayer::windowAt(double elapsedSamples, double grainLength) const noexcept
{
    const double tablePosition = std::clamp(elapsedSamples / grainLength, 0.0, 1.0) * hannTableSize;

    const size_t tableIndex = static_cast<size_t>(tablePosition);
    const size_t tableNext  = std::min(tableIndex + 1, static_cast<size_t>(hannTableSize));

    const float tableFraction = static_cast<float>(tablePosition - static_cast<double>(tableIndex));

    return hannTable[tableIndex] + (hannTable[tableNext] - hannTable[tableIndex]) * tableFraction;
}

void SlicePlayer::renderSlot(Slot& slot, int firstSample, int endSample) const noexcept
{
    const std::vector<float>& samples = corpus->fileSamples[static_cast<size_t>(slot.fileIndex)];

    const size_t lastIndex = samples.size() - 1;

    const int channelCount = output->getNumChannels();

    float* const* channels = output->getArrayOfWritePointers();

    for (int sample = firstSample; sample < endSample && slot.state != SlotState::Idle; ++sample) {
        const size_t index     = std::min(static_cast<size_t>(slot.position), lastIndex);
        const size_t nextIndex = std::min(index + 1, lastIndex);

        const float fraction     = static_cast<float>(slot.position - static_cast<double>(index));
        const float interpolated = samples[index] + (samples[nextIndex] - samples[index]) * fraction;
        float       value        = 0.0f;

        if (slot.kind == SlotKind::Grain) {
            const float window = windowAt(slot.elapsedSamples, slot.grainLength);

            value = interpolated * window * slot.fadeGain * slot.targetGain * grainScale[static_cast<size_t>(sample - firstSample)];
        } else {
            const float attack  = static_cast<float>(std::min(1.0, slot.elapsedSamples / fadeSamples));
            const float release = static_cast<float>(std::clamp((slot.endPosition - slot.position) / (fadeSamples * speed), 0.0, 1.0));

            value = interpolated * attack * release * slot.fadeGain * slot.targetGain;
        }

        for (int channel = 0; channel < channelCount; ++channel) {
            channels[channel][sample] += value;
        }

        slot.position       += speed;
        slot.elapsedSamples += 1.0;

        if (slot.state == SlotState::FadingOut) {
            slot.fadeGain -= slot.fadeStep;
        }

        if (slot.position >= slot.endPosition || slot.fadeGain <= 0.0f || (slot.kind == SlotKind::Grain && slot.elapsedSamples >= slot.grainLength)) {
            slot.state = SlotState::Idle;
        }
    }
}
