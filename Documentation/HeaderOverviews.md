# Writing C++ header overviews

Write for a developer who knows C++ and basic audio but is new to Kit-Cat. A contributor should understand the block before reading the declarations.

## Write from the code

Read the entire header, including the declarations below the overview. Follow an ordinary use through the implementation and a caller or test. Check the original change or design discussion if the reason is unclear, then check that it still applies. Keep the investigation and change history outside the block.

- Start with what the type represents and the job it does. A particular use can illustrate that job.
- Name the object doing the work and what it acts on. Introduce a project term in ordinary words where it first appears. Explain each name in a pair, including who owns a value or which event changes it. If the reader needs more detail, point to the exact function or guide section.
- Explain the decision a maintainer might question. Give the concrete consequence of the alternative. Keep constraints on timing, ownership, threads and failure when they affect what a caller can rely on.

## Examples

The keyboard assigns a short section of recorded audio to a key. Show how a key press changes that assignment and how playback reads it.

[KeyboardBar](../Source/Editor/KeyboardBar.cppm)

```cpp
/*
    KeyboardBar lets the user assign a recorded sound to a MIDI key. Pressing a key can change its
    assignment. Dragging across other keys plays the sounds already assigned to them. Treating
    each crossing as a new press would overwrite those assignments while the user was listening to
    them.
*/
```

[NoteMappings](../Source/Processor/Document/NoteMappings.cppm)

```cpp
/*
    NoteMappings records which numbered section of audio each MIDI key plays. It saves the
    assignments as text in MidiMappings so undo and restore can replace them together. A listener
    also updates one atomic integer per key. During playback, sliceFor can then read a single
    number without parsing text or waiting for the editor.
*/
```

## Review in isolation

Read the block on its own. For each unfamiliar word, name or abbreviation, point to the words in this block that explain it. A reader who has to remember a neighbouring file is missing context. Explain both sides of a distinction, such as the two positions of a switch or the data private to one voice and the data available to several. If the detail does not help a contributor understand this file, cut it.

Use one main idea per sentence. At 80 words, reread for secondary details. Keep necessary constraints even when they take more space.

Give each sentence one main idea. Replace vague phrases before adding sentences. At 80 words, reread for secondary details. Keep essential constraints even when they take more space.

When behaviour changes, check the responsible header even if only its implementation changed. Rewrite the affected explanation and verify the complete block again.

## Placement and check

Each `.h` and `.cppm` under `Source/` and `Tests/` has one `/* ... */` block after includes, module declarations and imports, before the first declaration. Put the delimiters on separate lines at the left margin. Indent prose four spaces and wrap near 100 columns. No other code comments are allowed.

Run the structural check on all headers or on one file. It checks placement and formatting. The reader must still verify accuracy and relevance.

```bash
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source/Processor/Corpus/CorpusLoader.cppm
```
