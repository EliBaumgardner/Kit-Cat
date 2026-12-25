# Writing C++ header overviews

A Kit-Cat header should tell a developer what this file contributes to the instrument. Assume the reader knows C++ and basic audio. The first sentence should tell them whether this is where to change the behaviour they care about.

## Write from the code

Read the complete header and follow a use through the implementation to a caller or test. Name the type or the shared purpose of the file. Describe the decision it owns and the effect a user or caller can observe. Keep code names for places where a reader needs to find a contract.

## One note, three responsibilities

“A MIDI key plays a recorded sound” could introduce several files. Ask what would have to change in each one.

- [KeyboardBar](../Source/Editor/KeyboardBar.cppm) distinguishes the initial press from keys crossed during a drag. This is where to look if dragging is being reported as a fresh press.
- [MappingSession](../Source/Editor/MappingSession.cppm) decides whether that gesture changes the assignment. A drag can play an existing sound without assigning the selected slice to every key crossed.
- [NoteMappings](../Source/Processor/Document/NoteMappings.cppm) keeps the assignments in the document and supplies the slice number playback reads for a note. This is where to look if undo changes the document but the next note still plays the wrong sound.

[EditorWiringTests](../Tests/Integration/EditorWiringTests.cpp) follows a drag across a mapped key. [Architecture](Architecture.md#assigning-a-sound-to-a-key) explains why the note that teaches an assignment can still play its old sound.

## Review in isolation

1. Hide the filename and type name. Does the opening still distinguish this responsibility from its neighbour?
2. Identify who acts, what changes and when. If work crosses threads, check who produces the result, who reads it and what happens if the reader falls behind.
3. Test the explanation against a different outcome. If a second load overtakes the first, which recordings become playable? Verify the answer in a caller or test.
4. Remove examples that take the place of an explanation. Keep the detail that changes what a caller can rely on. For a test fixture, say what the test controls and what it can observe.

Recheck the whole block when behaviour changes. At 80 words, look for details better explained in the architecture guide.

## Placement and check

Each `.h` and `.cppm` under `Source/` and `Tests/` has one `/* ... */` block after includes, module declarations and imports, before the first declaration. Put the delimiters on separate lines at the left margin. Indent prose four spaces and wrap near 100 columns. Keep implementation details out of the overview.

Run the structural check on all headers or on one file. For a separate JuceKit checkout, use its Tools directory in the commands below. It checks placement and formatting. The reader must still verify accuracy and relevance.

```bash
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/Tools/CheckHeaderOverviews.py Source/Processor/Corpus/CorpusLoader.cppm
```
