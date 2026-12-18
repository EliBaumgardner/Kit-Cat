#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Support/TestCorpus.h"
#include "Support/TestProcessor.h"

#include <cmath>

TEST_CASE("processBlock stays realtime-safe while matching live input, playing MIDI, browsing, retuning and republishing", "[realtime]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize  = 512;
    constexpr int blockCount = 600;

    KitCatAudioProcessor processor;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    double phase = 0.0;

    float loudest = 0.0f;

    processor.prepareToPlay(sampleRate, blockSize);
    processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(300, 5)));
    setParameter(processor, StateIdentifiers::LiveMatchingEnabled, 1.0f);

    for (int note = 48; note < 72; ++note) {
        processor.noteMappings.map(note, note % 40);
    }

    const juce::uint8 sysex[] = { 0xf0, 0x7e, 0x00, 0x09, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0xf7 };

    for (int block = 0; block < blockCount; ++block) {
        const double frequency = 110.0 * std::pow(2.0, static_cast<double>(block % 48) / 12.0);

        const bool silent = block % 40 >= 34;

        if (block % 100 == 50) {
            setParameter(processor, StateIdentifiers::PitchWeight, static_cast<float>(block % 300) / 300.0f);
            setParameter(processor, StateIdentifiers::CandidateCount, static_cast<float>(1 + block % 7));
            setParameter(processor, StateIdentifiers::RepetitionPenalty, static_cast<float>(block % 200) / 200.0f);
            setParameter(processor, StateIdentifiers::FadeMilliseconds, static_cast<float>(1 + block % 50));
            setParameter(processor, StateIdentifiers::LengthMilliseconds, static_cast<float>(block % 400));
        }

        if (block % 200 == 150) {
            const float liveMatching = static_cast<float>(block % 400 >= 200);

            setParameter(processor, StateIdentifiers::LiveMatchingEnabled, liveMatching);
        }

        midi.clear();

        if (block % 3 == 0) {
            midi.addEvent(juce::MidiMessage::noteOn(1, 48 + block % 24, 0.7f), block % blockSize);
            midi.addEvent(juce::MidiMessage::noteOff(1, 48 + (block + 12) % 24), (block * 7) % blockSize);
            midi.addEvent(sysex, static_cast<int>(sizeof(sysex)), 3);
        }

        if (block == blockCount / 2) {
            processor.corpusPublisher.publish(std::make_shared<CorpusAnalysis::Result>(makeTestCorpus(400, 9)));
        }

        if (block % 25 == 0) {
            processor.slicePlayer.commands.push({ SlicePlayer::CommandKind::Play, block % 300 });
        }

        if (block % 90 == 0) {
            processor.slicePlayer.commands.push({ SlicePlayer::CommandKind::FadeOutAll, -1 });
        }

        for (int sample = 0; sample < blockSize; ++sample) {
            float value = 0.0f;

            if (! silent) {
                value = static_cast<float>(0.4 * std::sin(phase));
            }

            phase += 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;

            buffer.setSample(0, sample, value);
            buffer.setSample(1, sample, value);
        }

        processor.processBlock(buffer, midi);

        loudest = std::max(loudest, buffer.getMagnitude(0, 0, blockSize));
    }

    CHECK(loudest > 0.0f);
}
