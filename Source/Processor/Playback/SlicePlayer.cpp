module;

#include "Libraries/JuceMacros.h"

module KitCat.Processor;

import KitCat.Analysis;
import KitCat.Libraries;
import std;

void SlicePlayer::prepare(double sampleRate)
{
    jassert(sampleRate > 0.0);

    hostSampleRate = SliceAnalysis::sampleRate;

    if (sampleRate > 0.0) {
        hostSampleRate = sampleRate;
    }

    slots.fill({});
    releaseSlots.fill({});

    for (int index = 0; index <= hannTableSize; ++index) {
        const double phase = juce::MathConstants<double>::twoPi * index / hannTableSize;

        hannTable[static_cast<std::size_t>(index)] = static_cast<float>(0.5 * (1.0 - std::cos(phase)));
    }
}

void SlicePlayer::beginBlock(juce::AudioBuffer<float>& buffer, const CorpusAnalysis::Result* blockCorpus, double fadeSeconds, double lengthSeconds) noexcept
{
    std::uint64_t generation = 0;

    if (blockCorpus != nullptr) {
        generation = blockCorpus->generation;
    }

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

void SlicePlayer::start(SlotKind kind, int sliceIndex, float gain, int sampleInBlock) noexcept
{
    if (output == nullptr || corpus == nullptr || sliceIndex < 0 || sliceIndex >= static_cast<int>(corpus->slices.size())) {
        return;
    }

    const int startSample = std::clamp(sampleInBlock, renderedUpTo, output->getNumSamples());

    renderTo(startSample);

    const CorpusAnalysis::Slice& slice = corpus->slices[static_cast<std::size_t>(sliceIndex)];

    const double      startPosition = static_cast<double>(slice.sound.startSample);
    const double      endPosition   = spanEnd(slice);
    const double      grainLength   = std::max(1.0, (endPosition - startPosition) / speed);
    const std::size_t chosen        = chooseSlot(kind);

    if (slots[chosen].state != SlotState::Idle) {
        release(slots[chosen]);
    }

    slots[chosen] = { .state       = SlotState::Playing,
                      .kind        = kind,
                      .fileIndex   = slice.fileIndex,
                      .position    = startPosition,
                      .endPosition = endPosition,
                      .grainLength = grainLength,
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

void SlicePlayer::renderTo(int endSample) noexcept
{
    for (int first = renderedUpTo; first < endSample; first += chunkSize) {
        const int chunkEnd = std::min(first + chunkSize, endSample);

        renderChunk(first, chunkEnd);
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

    sumGrainWindows(length);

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

void SlicePlayer::sumGrainWindows(int length) noexcept
{
    std::fill_n(grainScale.begin(), length, 0.0f);

    for (const std::array<Slot, slotCount>* pool : { &slots, &releaseSlots }) {
        for (const Slot& slot : *pool) {
            if (slot.state == SlotState::Idle || slot.kind != SlotKind::Grain) {
                continue;
            }

            for (int offset = 0; offset < length && slot.elapsedSamples + offset < slot.grainLength; ++offset) {
                grainScale[static_cast<std::size_t>(offset)] += windowAt(slot.elapsedSamples + offset, slot.grainLength);
            }
        }
    }

    for (int offset = 0; offset < length; ++offset) {
        grainScale[static_cast<std::size_t>(offset)] = 1.0f / std::max(1.0f, grainScale[static_cast<std::size_t>(offset)]);
    }
}

void SlicePlayer::renderSlot(Slot& slot, int firstSample, int endSample) const noexcept
{
    const std::vector<float>& samples = corpus->fileSamples[static_cast<std::size_t>(slot.fileIndex)];

    const std::size_t lastIndex = samples.size() - 1;

    const int channelCount = output->getNumChannels();

    float* const* channels = output->getArrayOfWritePointers();

    for (int sample = firstSample; sample < endSample && slot.state != SlotState::Idle; ++sample) {
        const std::size_t index     = std::min(static_cast<std::size_t>(slot.position), lastIndex);
        const std::size_t nextIndex = std::min(index + 1, lastIndex);

        const float fraction     = static_cast<float>(slot.position - static_cast<double>(index));
        const float interpolated = samples[index] + (samples[nextIndex] - samples[index]) * fraction;
        const float value        = sampleValue(slot, interpolated, sample - firstSample);

        const bool grainEnded = slot.kind == SlotKind::Grain && slot.elapsedSamples + 1.0 >= slot.grainLength;

        for (int channel = 0; channel < channelCount; ++channel) {
            channels[channel][sample] += value;
        }

        slot.position       += speed;
        slot.elapsedSamples += 1.0;

        if (slot.state == SlotState::FadingOut) {
            slot.fadeGain -= slot.fadeStep;
        }

        if (slot.position >= slot.endPosition || slot.fadeGain <= 0.0f || grainEnded) {
            slot.state = SlotState::Idle;
        }
    }
}

void SlicePlayer::release(const Slot& slot) noexcept
{
    const float takeoverStep = static_cast<float>(1.0 / std::max(minimumFadeSamples, takeoverFadeSeconds * hostSampleRate));

    const auto releaseGain = [](const Slot& releaseSlot) {
        if (releaseSlot.state == SlotState::Idle) {
            return releasedFadeGain;
        }

        return releaseSlot.fadeGain;
    };

    auto quietest = std::min_element(releaseSlots.begin(), releaseSlots.end(), [&releaseGain](const Slot& a, const Slot& b) { return releaseGain(a) < releaseGain(b); });

    *quietest          = slot;
    quietest->state    = SlotState::FadingOut;
    quietest->fadeStep = std::max(slot.fadeStep, takeoverStep);
}

std::size_t SlicePlayer::chooseSlot(SlotKind kind) const noexcept
{
    std::size_t chosen = 0;

    for (std::size_t index = 0; index < slots.size(); ++index) {
        const Slot& candidate = slots[index];
        const Slot& current   = slots[chosen];

        const bool candidateMatches = candidate.kind == kind;
        const bool currentMatches   = current.kind == kind;
        const bool sameStanding     = candidateMatches == currentMatches;

        bool takesOver = candidateMatches && ! currentMatches;

        if (candidate.state == SlotState::Idle) {
            return index;
        }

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

float SlicePlayer::windowAt(double elapsedSamples, double grainLength) const noexcept
{
    const double tablePosition = std::clamp(elapsedSamples / grainLength, 0.0, 1.0) * hannTableSize;

    const std::size_t tableIndex = static_cast<std::size_t>(tablePosition);
    const std::size_t tableNext  = std::min(tableIndex + 1, static_cast<std::size_t>(hannTableSize));

    const float tableFraction = static_cast<float>(tablePosition - static_cast<double>(tableIndex));

    return hannTable[tableIndex] + (hannTable[tableNext] - hannTable[tableIndex]) * tableFraction;
}

float SlicePlayer::sampleValue(const Slot& slot, float interpolated, int offset) const noexcept
{
    const double remaining = slot.endPosition - slot.position;

    if (slot.kind == SlotKind::Grain) {
        const float window = windowAt(slot.elapsedSamples, slot.grainLength);
        const float scale  = grainScale[static_cast<std::size_t>(offset)];

        return interpolated * window * slot.fadeGain * slot.targetGain * scale;
    }

    const float attack  = static_cast<float>(std::min(1.0, slot.elapsedSamples / fadeSamples));
    const float release = static_cast<float>(std::clamp(remaining / (fadeSamples * speed), 0.0, 1.0));

    return interpolated * attack * release * slot.fadeGain * slot.targetGain;
}

double SlicePlayer::spanEnd(const CorpusAnalysis::Slice& slice) const noexcept
{
    const double fileEnd = static_cast<double>(corpus->fileSamples[static_cast<std::size_t>(slice.fileIndex)].size());

    const double fixedEnd = static_cast<double>(slice.sound.startSample) + lengthCorpusSamples;

    if (lengthCorpusSamples > 0.0) {
        return std::min(fixedEnd, fileEnd);
    }

    return static_cast<double>(slice.sound.endSample);
}
