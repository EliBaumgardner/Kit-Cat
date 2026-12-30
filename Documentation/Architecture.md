# Kit-Cat architecture

Kit-Cat plays short sections of recordings called **slices**. A recording or folder and its analysed slices form a **corpus**. Live input, MIDI notes and clicks on the map all reach the same player. They differ in how they choose a slice.

- **Live audio** supplies a sound to match. The processor compares the input with the recorded slices and plays a short, overlapping grain from one of the closest matches.
- **MIDI** supplies a note number. The processor looks up the slice assigned to that note and starts it at the note's position in the audio block.
- **The map** supplies a slice number directly. The editor queues the request for the player to read at the start of a block.

The common reference is a slice number. It only has meaning within a particular analysis. That explains why playback keeps one corpus for a whole block and why restoring a project tries to recover the original slice boundaries.

The [README](../README.md) explains how to play the instrument. [Modules](Modules.md) shows where to change each part.

## 1. The two roots

The host creates a `KitCatPlugin`. Its processor, `KitCatAudioProcessor`, owns the recordings, assignments and playback for the life of the instance. The host can open and close the `KitCatAudioProcessorEditor` window without interrupting the sound.

<img src="media/architecture-ownership.svg" alt="Ownership tree: the processor owns four layers (settings, corpus, live engine, output channels); the editor owns the views, the window plumbing and references into the processor" width="100%">

*Figure 1. What owns what. A box inside a box is a member its container owns.*

A project can reopen with the plugin window closed. The processor still needs to restore the recordings and key assignments before a MIDI note can play its sound. The editor keeps the unfinished choice of a key or a dot. Closing it loses that selection and preserves completed assignments.

The plugin creates the editor and gives it access to the processor. The editor listens for changes to the corpus and assignments. The audio thread reports playback through queues, so it never needs a reference to a window.

## 2. The processor

The processor coordinates four kinds of work. The folders below are relative to `Source/Processor/`.

| Responsibility | Folder | When it runs |
|---|---|---|
| Save settings and MIDI assignments | `Document/` | The message thread edits the document. Playback reads individual values. |
| Prepare and publish recordings | `Corpus/` | A worker analyses files. The message thread publishes the result. |
| Match input and mix sounds | `Playback/` | The audio thread processes each block. |
| Report playback to the window | `Channels/` | The audio thread writes events. The editor reads them on a timer. |

### 2.1 Settings

The processor saves the control values, the location of the recordings, MIDI assignments, the Learn setting, colour presets and patch information. It also saves the analysis needed to find the same slices again. The audio stays in the original files.

A key assignment has two readers. Undo and project restore need the whole set of assignments. Playback needs the answer to one question at the instant a note arrives. `NoteMappings` listens to the saved mapping property and updates an atomic slice number for each key. Editing, undoing and restoring all update playback through that listener.

A host can request a save from another thread. `JuceKit::StateCopy` keeps a copy built on the message thread, where the editable document lives. A save can fall back to the previous complete copy if a refresh takes too long. The processor writes the current parameter values into the copy before serialising it.

A patch uses the same state as a host project. `KitUI::PatchControls` handles the user's file choices and prompts. `JuceKit::PatchFiles` remembers the destination, tracks unsaved edits and keeps a version of the file contents the patch last read or wrote, so a save that finds other contents on disk is reported before anything is replaced. A restore hands it the version of the bytes it was given, which is how a song reopened later tells its own file from one another song has replaced. The processor implements `JuceKit::PatchStore` because only Kit-Cat knows how to validate and restore its own contents.

### 2.2 Corpus

When the user chooses a recording, `CorpusLoader` takes a copy of the analysis settings and requests a fade of playing slices. It gives the work to a background thread. The map stays visible but cannot trigger a slice while the request is pending.

1. `SliceAnalysis` converts each recording to mono at 44.1 kHz. It cuts at detected attacks or at regular intervals and measures pitch and timbre within each slice.
2. `CorpusAnalysis` uses those measurements in two ways. `MapLayout` places similar sounds near one another for browsing. `CorpusIndex` organises the measurements for fast comparison with live audio. Changing the map layout can move the dot the user clicks without changing how close a match sounds.
3. `JuceKit::LatestJob` delivers the latest request's result on the message thread. Earlier work can stop when it detects that its result is no longer needed. Even if it finishes, it cannot replace the newer choice. A failed analysis leaves the previous corpus published.

Reopening a project reads the audio files again. A usable saved analysis restores the slice boundaries and map positions. If that fails and the recordings can still be located, Kit-Cat tries a fresh analysis and warns that a key can now play a different sound.

### 2.3 Live engine

The host supplies one **audio block** per call to `processBlock`. The processor must finish it without allocating memory, locking or waiting for the editor.

1. The processor takes the current corpus for the entire block. `SlicePlayer` reads the queued map requests and drops voices that belong to a replaced corpus.
2. The processor handles MIDI notes in sample order. With live matching enabled, it also mixes the input channels to mono and feeds the result to `LiveInput`.
3. Every 256 samples at the analysis rate, `TargetAnalyser` measures the last 1024 samples. This interval between measurements is a **hop**. The windows overlap, and their timing continues across host block boundaries.
4. If the input reaches the gate threshold, `TargetMatcher` compares timbre and, when both pitches are reliable, pitch. It can penalise recent choices. Variation determines how many of the best candidates take part in a weighted draw. The chosen slice's position tells the editor where to show the match.
5. Each time a sound starts, `SlicePlayer` renders the mix up to that sample before adding the new voice. It renders the remaining samples at the end of the block. The host receives the mix of recorded sounds. The live input only guides the choice.

### 2.4 Output channels

Playback sends the audio buffer to the host and reports activity to the editor through `AudioUIBridge`. Separate queues carry the live match position, flashes for triggered slices and incoming MIDI notes. If one fills, the writer drops new events for that queue. The sound continues, but the editor can miss a highlight or a note intended for Learn.

## 3. The editor

The editor connects four views. `CorpusBar` starts a load and displays its progress. `ParameterPanel` shows one group of controls at a time over the map, so changing the panel width leaves the dots in place. `CorpusMap` lets the user explore those dots and shows which slices are playing. `KeyboardBar` shows the assignments and the key currently selected for editing.

The map and the keyboard share a decision. When the user chooses a sound, should Kit-Cat simply play it or also change a key assignment? `MappingSession` makes that decision because it can see the selections in both views.

### Assigning a sound to a key

Clicking a dot asks to hear the slice and selects it for assignment. Dragging over another dot only asks to hear it. The keyboard makes a similar distinction between the key pressed first and the keys crossed during a drag. `MappingSession` uses that distinction to let the user listen without overwriting assignments.

Suppose the user selects an unassigned snare slice, enables Learn and plays a MIDI key that already triggers a kick. The audio thread looks up the key immediately and plays the kick. The editor later reads the note from its queue. With the snare selected and no key selected, Learn changes the assignment. The next press after that edit plays the snare.

Closing the editor removes the timer that processes Learn events. Existing mappings still play because the processor owns them. [MappingSessionTests](../Tests/Unit/MappingSessionTests.cpp) exercises the selection rules and [EditorWiringTests](../Tests/Integration/EditorWiringTests.cpp) checks how the views apply them.

## 4. How the parts talk

The worker can take seconds to analyse a folder. The audio thread needs a usable answer at the start of the next block. The message thread connects them by publishing a finished corpus and keeping earlier versions alive while playback can still read them.

<img src="media/architecture-dataflow.svg" alt="Data flow across the worker thread, the message thread, the lock-free hand-off and the audio thread" width="100%">

*Figure 2. The paths between the worker thread, the message thread and the audio thread.*

### Replacing a corpus during playback

Suppose the matcher has chosen slice 12 and a new analysis finishes before the player starts it. The current block still holds the old corpus. The player reads slice 12 from the same recordings the matcher searched. The next block sees the replacement and clears voices that refer to the old recordings.

`JuceKit::SnapshotPublisher` lets the message thread tell whether a block could still hold the previous version. Between blocks it can release that version immediately. During a block it keeps the old version until the block has ended, so the audio thread never has to free the recordings. [PlaybackTests](../Tests/Unit/PlaybackTests.cpp) checks both timings.

Individual commands have different requirements. A queue preserves their order and can fill up. An atomic parameter only needs to hold its current value. That is why a new pitch weight can replace an older one directly while the editor sends separate requests to play successive sounds.

## 5. What FluCoMa does, and what is written here

| From [FluCoMa](https://www.flucoma.org/) (`flucoma-core`, BSD-3) | Written for Kit-Cat |
|---|---|
| STFT, mel filterbank, DCT (MFCCs) | Live analysis: streaming resampler, ring buffer, hop scheduling, input gate |
| Onset detection and segmentation | The live YIN-FFT pitch step, a port of `YINFFT` onto preallocated buffers, tested identical |
| YIN-FFT pitch (offline analysis) | KD-tree and an allocation-free *k*-nearest search, exact under the timbre and pitch distance |
| Standardisation, normalisation | Matching distance, weighted random choice, repetition penalty |
| KD-tree and spectral embedding inside UMAP | UMAP training, a port of `UMAP::train` that can stop part-way, tested identical |
| | Grain player, anti-alias low-pass, corpus publisher, audio-to-editor bridge |
| | Corpus loading, patches, the interface and the map, MIDI note mapping |

## 6. Latency

Three intervals matter when listening for the response to a new sound.

- **Time to the first grain.** The processor can start a grain at the next analysis hop that clears the input gate. At 44.1 kHz a hop takes about 5.8 ms. [LiveMatchingTests](../Tests/Integration/LiveMatchingTests.cpp) checks that a test tone produces output within one hop plus a small resampling allowance across several host rates and block sizes.
- **Time to recognise the sound.** The first comparison uses a 23 ms window that still contains samples from before the attack. Later hops include progressively more of the new sound, so the best match can change after the first grain starts.
- **Time for a grain to reach full level.** The volume rises and falls along a Hann window. A 60 ms grain reaches its peak after 30 ms, even if the processor started it immediately.

The audio interface adds its own buffering. The plugin reports no additional latency to the host.

## 7. Modules and layers

[Modules](Modules.md) describes the responsibilities and import relationships of the C++ modules. [JuceKit.json](../JuceKit.json) names their folders and dependencies. The build discovers partitions in those folders and generates each module's public interface.

The processor can use JuceKit's queues and patch handling without depending on its controls. The `SourceLayers` test rejects uses of `KitUI::` and imports of JUCE interface headers under `Source/Processor/`. It also catches dependencies that lead back to the folder where they started.

External libraries enter through header units. These make macros available in the importing file, which matters for JUCE platform checks. Import JUCE before testing a `JUCE_` macro or the compiler can silently leave out the code for that platform.

| Header unit | Use |
|---|---|
| `JuceKit/JuceProcessor.h` | Audio, graphics and data types for analysis and playback |
| `JuceKit/JuceInterface.h` | Windows and controls for the editor and plugin |
| [Libraries/FluCoMa.h](../Source/Libraries/FluCoMa.h) | Analysis algorithms and Eigen types for file analysis and live input |
| `JuceKit/Catch2.h` | Test registration and assertions |

To inspect the slices and map positions for a recording without running the plugin, build `KitCatProbe`. It links the analysis library and runs it from the command line.

## 8. Tests

Start in `Tests/Unit/` for a decision one component makes. Use `Tests/Integration/` when the result depends on several components, files on disk, the message loop or a host audio block. The shared setup in `Tests/Support/` provides known signals, synthetic corpora and host parameter changes.

| Test | Checks |
|---|---|
| `MatchingTests` | the KD-tree search against an exhaustive search; variation, the repetition penalty, a new corpus, an unmatchable corpus |
| `LiveMatchingTests` | grains answer a drum loop, never before the onset and within one hop, at three rates and three block sizes |
| `TargetAnalyserTests` | level and nearest note of sines, silence, and the live pitch step against FluCoMa's `YINFFT` |
| `SliceAnalysisTests` | settings ranges, granular and onset slicing, stopping, resampling and anti-aliasing, a changed file |
| `CorpusFileTests` | saving and loading an analysis, a moved folder, damaged or mismatched files, skipped files |
| `PatchTests` | a patch round trip of analysis, mappings and settings; unsaved changes; a patch restored from a song and a file replaced on disk; refused files; a new patch; untitled names; the recent list; the save button and the leave prompt |
| `CorpusLoaderTests` | publishing, a failed or superseded analysis, restoring a project, falling back to analysing again |
| `StateTests` | every parameter round trip, a save from another thread, a version-1 state, bad values, a foreign state, undo, MIDI learn, the tail |
| `MapLayoutTests` | the ported UMAP against FluCoMa's `UMAP::train` with the same seed, and stopping part-way |
| `MappingSessionTests` | every mapping gesture, a new corpus, learn |
| `MidiMappingTests` | `NoteMappings` text, undo and saved state; note-ons in `processBlock`; `KitUI::PianoKeyboard` |
| `PlaybackTests` | slot takeover, sample-accurate starts, commands, slice length, grain length at 96 kHz, overlap level, freeing a replaced corpus |
| `CorpusMapTests` | arrow-key focus, Return and Space, a frozen map, accessibility |
| `EditorWiringTests` | the editor's wiring from gestures to edits, selections and sound, with no window opened |
| `RealtimeTests` | 600 blocks of every audio-thread path under RealtimeSanitizer; built only with `KITCAT_REALTIME_SANITIZER` |
| `SourceLayers` | no dependency cycle between folders under `Source/`, and no `.cpp` importing a module its own module already gives it |
| `HeaderOverviews` | one overview block in every header, in the form `Documentation/HeaderOverviews.md` sets |
| `JuceConditions` | no file under `Source/` or `Tests/` tests a `JUCE_` macro, as `#if JUCE_WINDOWS` does, with no JUCE import above it, where the condition would be false without a warning |

```bash
cmake --build cmake-build-debug --target KitCat_Tests
(cd cmake-build-debug && ctest --parallel --output-on-failure)
```

The RealtimeSanitizer test is built in a tree of its own outside the repository:

```bash
cmake -B ../Kit-Cat-rtsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKITCAT_REALTIME_SANITIZER=ON
cmake --build ../Kit-Cat-rtsan --target KitCat_RealtimeTests && ../Kit-Cat-rtsan/KitCat_RealtimeTests
```

`KITCAT_ADDRESS_SANITIZER`, `KITCAT_WARNINGS_AS_ERRORS` and `KITCAT_FUNCTION_EFFECTS` are the other check builds. Two things are left to a hand check in a host: which component JUCE sends a click or key to, and the keyboard bar telling a pressed key from one a drag reaches. Drawing and layout are checked by eye.
