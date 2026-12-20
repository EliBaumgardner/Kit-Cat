module KitCat.Processor;

import "Libraries/JuceProcessor.h";
import std;

NoteMappings::NoteMappings(juce::ValueTree settings, juce::UndoManager& undoManager)
    : settings   (settings),
      undoManager(undoManager)
{
    for (std::atomic<int>& slice : slices) {
        slice.store(unmapped, std::memory_order_relaxed);
    }

    this->settings.addListener(this);

    valueTreePropertyChanged(this->settings, StateIdentifiers::MidiMappings);
}

NoteMappings::~NoteMappings()
{
    settings.removeListener(this);
}

void NoteMappings::map(int noteNumber, int sliceIndex)
{
    std::array<int, noteCount> table = readTable();

    if (noteNumber < 0 || noteNumber >= noteCount || sliceIndex < 0 || sliceIndex > maximumSlice) {
        return;
    }

    table[static_cast<std::size_t>(noteNumber)] = sliceIndex;

    write(table);
}

void NoteMappings::unmapNote(int noteNumber)
{
    std::array<int, noteCount> table = readTable();

    if (noteNumber < 0 || noteNumber >= noteCount) {
        return;
    }

    table[static_cast<std::size_t>(noteNumber)] = unmapped;

    write(table);
}

void NoteMappings::unmapSlice(int sliceIndex)
{
    std::array<int, noteCount> table = readTable();

    for (int& slice : table) {
        if (slice == sliceIndex) {
            slice = unmapped;
        }
    }

    write(table);
}

void NoteMappings::clear()
{
    std::array<int, noteCount> table;

    table.fill(unmapped);

    write(table);
}

void NoteMappings::setLearnEnabled(bool enabled)
{
    settings.setProperty(StateIdentifiers::MidiLearn, enabled, nullptr);
}

int NoteMappings::sliceFor(int noteNumber) const noexcept
{
    if (noteNumber < 0 || noteNumber >= noteCount) {
        return unmapped;
    }

    return slices[static_cast<std::size_t>(noteNumber)].load(std::memory_order_relaxed);
}

int NoteMappings::firstNoteFor(int sliceIndex) const
{
    for (int note = 0; note < noteCount; ++note) {
        const int slice = slices[static_cast<std::size_t>(note)].load(std::memory_order_relaxed);

        if (slice == sliceIndex) {
            return note;
        }
    }

    return unmapped;
}

bool NoteMappings::isLearnEnabled() const
{
    return static_cast<bool>(settings.getProperty(StateIdentifiers::MidiLearn, true));
}

int NoteMappings::parseSlice(const juce::String& text)
{
    const juce::String digits = text.trim();

    if (digits.isEmpty() || digits.length() > maximumSliceDigits || ! digits.containsOnly("0123456789")) {
        return unmapped;
    }

    const juce::int64 value = digits.getLargeIntValue();

    if (value > maximumSlice) {
        return unmapped;
    }

    return static_cast<int>(value);
}

void NoteMappings::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property == StateIdentifiers::MidiMappings) {
        std::array<int, noteCount> table;

        const juce::String text = tree[property].toString();

        const juce::StringArray pairs = juce::StringArray::fromTokens(text, ",", "");

        table.fill(unmapped);

        for (const juce::String& pair : pairs) {
            const int colonPosition = pair.indexOfChar(':');

            if (colonPosition > 0) {
                const int note  = parseSlice(pair.substring(0, colonPosition));
                const int slice = parseSlice(pair.substring(colonPosition + 1));

                if (note >= 0 && note < noteCount && slice >= 0) {
                    table[static_cast<std::size_t>(note)] = slice;
                }
            }
        }

        for (std::size_t note = 0; note < table.size(); ++note) {
            slices[note].store(table[note], std::memory_order_relaxed);
        }

        if (onChanged != nullptr) {
            onChanged();
        }
    }
}

void NoteMappings::write(const std::array<int, noteCount>& table)
{
    juce::StringArray pairs;

    for (int note = 0; note < noteCount; ++note) {
        const int slice = table[static_cast<std::size_t>(note)];

        if (slice >= 0) {
            const juce::String pair = juce::String(note) + ":" + juce::String(slice);

            pairs.add(pair);
        }
    }

    const juce::String text = pairs.joinIntoString(",");

    settings.setProperty(StateIdentifiers::MidiMappings, text, &undoManager);
}

std::array<int, NoteMappings::noteCount> NoteMappings::readTable() const
{
    std::array<int, noteCount> table;

    for (std::size_t note = 0; note < table.size(); ++note) {
        table[note] = slices[note].load(std::memory_order_relaxed);
    }

    return table;
}
