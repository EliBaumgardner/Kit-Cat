# Writing C++ header overviews

Write for a developer who knows C++ and the basics of audio but is new to Kit-Cat. After reading the block, the developer should understand the header's purpose, how the relevant parts of the program work together and where to look next.

This is SequenceTree's standard (`SequenceTree/Documentation/HeaderOverviews.md`), with Kit-Cat's paths and examples.

## When and where

Every `.h` and every module interface (`.cppm`) gets one `/* ... */` block after the includes, the module declaration and the imports, and before the first declaration. Put the delimiters on separate lines at the left margin. Indent the text four spaces and wrap near 100 columns. No other code comments are allowed. A header or module interface speaks for its `.cpp` too.

Write the overview with a new header. Whenever behaviour changes, check the responsible header even if only a `.cpp` changed. Correct a misleading or incomplete explanation in the same edit. Leave an accurate overview alone.

## Decide what belongs

1. **Trace one ordinary use.** Read the declarations, implementation and relevant callers. Follow the input or user action to its result. Verify who makes each decision. Check exceptions before claiming something always happens.
2. **Lead with purpose.** Name the class and the result it provides in Kit-Cat. For a header of related types or values, explain what connects them and which distinction matters to code using them.
3. **Explain the essential relationship.** Identify who supplies what, what the class does with it and who receives the result. Explain why a mechanism matters through its effect. Include ownership, threading or a constraint when omitting it would give a reader the wrong understanding of the class.
4. **Keep the scope local.** Document decisions where they are made. Explain a consequence elsewhere only when the reader needs it there. Omit declaration inventories, private tuning values, change history, plans and walkthroughs of individual branches.

## Make the explanation explicit and searchable

- Name the actor and the action. Introduce each object before referring to it. If a reader could infer two meanings, repeat the specific noun. Use one term per concept. Remove repeated information and keep repeated terminology when it clarifies a relationship.
- Pair plain language with the exact code name that lets a reader investigate further. Name a function when it identifies where behaviour starts or passes between classes. Explain what the function does in that relationship.
- Define unfamiliar terms at first use. If the definition takes the reader away from the header's purpose, reconsider the detail. Never compress an explanation into shorthand the reader cannot look up.
- Give each sentence one main idea. Shorten the overview by removing secondary details. Keep every step needed to understand the remaining explanation.

## Examples

```cpp
/*
    CorpusPublisher hands each finished corpus to the audio thread, so a new analysis can replace
    the corpus while audio plays without the audio thread ever freeing one. The message thread keeps
    published, a shared_ptr, and the audio thread reads the same CorpusAnalysis::Result through an
    atomic pointer.

    processBlock holds a BlockScope, which makes blockEpoch odd while the block runs. publish frees
    the outgoing corpus at once when the epoch is even, and otherwise parks it in retiredCorpora.
    collectRetired, on the message thread, frees each parked corpus once the block that could read
    it has ended. CorpusLoader calls it after each publish and from a timer while a corpus is
    parked.

    Each published corpus gets a new generation, which tells SlicePlayer and TargetMatcher to forget
    the one before.
*/
```

The first sentence gives the result and the constraint that shapes the class. The second paragraph names each step a reader would search for (`BlockScope`, `publish`, `collectRetired`) and what it does in the hand-off. The memory ordering, the copy rules of `BlockScope` and the members that are not part of the hand-off are left to the declarations.

```cpp
/*
    CommandFifo passes plain structs from one thread to another in the order they were pushed. Each
    queue has one writer and one reader, and every message between the audio thread and the others
    crosses through one. SlicePlayer receives its Commands through a CommandFifo, and AudioUIBridge
    holds one for each kind of message to the editor.

    When the queue is full, push drops the command, counts it and returns false, so the writer
    never waits. takeDroppedCount lets the reader find out that something was lost. The queue holds
    exactly Capacity commands.
*/
```

A caller needs to know a command can be lost. Why the `juce::AbstractFifo` inside is one slot larger than `Capacity` does not change how a caller uses the queue. Choose details by their consequences. Neither example sets a length or paragraph count.

## Common failures

- **Opening with a noun phrase** ("The player of corpus audio: 24 slots, each ...") instead of the class's name and the result it gives.
- **Inventories.** Naming every private helper in passing (`readSlices`, `readSlice`, `sliceError`, `filesToJson`), which the declarations below already show.
- **Branch walkthroughs and tuning values.** Formulas, thresholds, the random generator or the filter's form, none of which changes how a caller uses the class.
- **Other classes' behaviour.** Telling the steps of `processBlock` again in `SlicePlayer`, or the mapping rules again in `KeyboardBar`. A fact belongs where the decision is made.
- **Long sentences.** Several ideas joined by semicolons, so the reader holds a list before reaching the point.
- **Growth by accretion.** Adding a clause for each change instead of rewriting the sentence it affects. An overview grows only when the class's purpose or relationships grow.

## Review the whole block

First read the draft without the source. Use only the draft to answer the applicable questions.

- What does this header contribute to Kit-Cat?
- Who does what, and where does the result go? For related values, what distinguishes them?
- Which exact name would I search for to follow the explanation? Does the prose explain that name's role?
- Could a term or reference mean something else to a newcomer?

Then check the answers against the current source. Verify each named symbol, relationship, timing claim and guarantee against its declaration, implementation or caller. Keep the evidence outside the header.

For each problem, identify the exact phrase and the missing fact, competing interpretation or conflicting code. Rewrite the affected sentence before adding a paragraph. Read the entire block again. Cut any sentence whose removal would leave the reader with the same understanding and the same ability to investigate.

## Run the check

From the repository root, the first command checks every header and module interface under `Source/` and `Tests/`; the second checks one. ctest runs the first as `HeaderOverviews`, and `HeaderOverviewFixtures` tests the checker itself. The checker is JuceKit's.

```bash
python3 External/JuceKit/CMake/CheckHeaderOverviews.py Source Tests
python3 External/JuceKit/CMake/CheckHeaderOverviews.py Source/Processor/Corpus/CorpusPublisher.cppm
```

You can also pass a directory or a `.cpp` file; the checker selects the module interface beside it. The check is structural: one block, in the right place, with the right delimiters and indent. It cannot tell whether the prose is clear or accurate. For that, give a reader the overview alone and ask the questions above.
