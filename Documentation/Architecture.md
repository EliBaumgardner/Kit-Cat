# Kit-Cat architecture

When live input reaches Kit-Cat, the plugin answers it with a grain of the corpus slice that sounds most like it. That answer depends on work done long before: an analysis on a worker thread sliced the corpus, described each slice and built a search index, and the message thread handed the finished corpus to the audio thread.

This guide follows that path from loading a corpus to the sound and the screen. For what the tool does and every setting, see the [README](../README.md). Each class is described in the overview at the top of its `.cppm`; this guide explains how the classes fit together and leaves their details there.

## 1. The two roots

Every object is owned by one of two classes. `KitCatAudioProcessor` (`Source/Processor/`) lives as long as the plugin instance and owns everything the sound depends on. `KitCatAudioProcessorEditor` (`Source/Editor/`) lives only while the window is open and owns the views.

<img src="media/architecture-ownership.svg" alt="Ownership tree: the processor owns four layers (settings, corpus, live engine, output channels); the editor owns the views, the window plumbing and references into the processor" width="100%">

*Figure 1. What owns what. A box inside a box is a member its container owns.*

The split follows lifetime. Closing the window destroys the editor and nothing else. That is why `CorpusLoader` and `undoManager` belong to the processor even though only the interface starts an analysis or an edit: a restored project starts an analysis with no editor open.

The processor never names the editor. The host creates `KitCatPlugin` (`Source/Plugin/`), which derives from the processor and adds `createEditor`. References run from the editor into the processor, taken in the editor's constructor, and never back. The editor learns about a finished analysis from `CorpusLoader`'s change messages, about mapping edits from `NoteMappings::onChanged`, and about the audio thread by draining `AudioUIBridge`.

## 2. The processor

The processor's members fall into four layers, each a folder under `Source/Processor/`.

| Layer | Members | Folder | Thread |
|---|---|---|---|
| 1. Settings | `parameters`, `settings`, `colourPresets`, `undoManager`, `noteMappings`, `patchFiles` | `Document/` | message; parameter values and `noteMappings.sliceFor` are also read on audio |
| 2. Corpus | `corpusLoader`, `corpusPublisher` | `Corpus/`, with the analysis in `Corpus/Analysis/` | analysed on a worker, published on message, read on audio |
| 3. Live engine | `liveInput`, `targetAnalyser`, `targetMatcher`, `slicePlayer` | `Playback/` | audio |
| 4. Output channels | `audioUIBridge` | `Channels/` | written on audio, read on message |

### 2.1 Settings

The settings are what a project saves. `parameters` is a `juce::AudioProcessorValueTreeState` built from the table in `Parameters`, and its state tree, `settings`, holds each host parameter as a `PARAM` child. Three more values are properties of `settings` rather than parameters: `CorpusPath`, the analysed file or folder; `MidiMappings`, which slice each MIDI note plays; and `MidiLearn`.

`NoteMappings` keeps the mappings as text in `MidiMappings`, because that is what an undo and a saved state can hold, and copies them into atomics for the audio thread. Every edit, undo, redo and restored state arrives through one listener on that property.

`getStateInformation` also saves the published corpus's analysis as JSON (`AnalysisData`), so a project reopens the corpus it was saved with instead of analysing it again.

A patch is that same saved state in a file. `patchFiles` (`PatchFiles`) names the file the state belongs to, keeps the recent list (`RecentPatches`) and tracks unsaved edits (`UnsavedChanges`, a listener on `settings` and `colourPresets`). `savePatchFile`, `loadPatchData` and `clearState` are the processor's file operations; the editor's `PatchControls` calls them, as SequenceTree's do.

### 2.2 Corpus

The audio thread cannot wait for an analysis or read a corpus that is still being built. This layer analyses on a worker thread and hands the audio thread only finished corpora.

1. `CorpusLoader::startJob` reads the analysis settings into a `CorpusAnalysis`, fades playback out, stops any earlier job and queues the new one on a single worker thread.
2. `CorpusAnalysis::analyse` runs on that thread. `SliceAnalysis` reads each file to mono at 44.1 kHz, the one corpus rate, and cuts it into slices at onsets or as grains, each with its mean MFCCs and pitch. `MapLayout`, a port of FluCoMa's UMAP, places the slices on a 2D map. `finish` builds the `CorpusIndex` that live matching searches and checks the result.
3. The finished `Result` returns to the message thread. `CorpusLoader` publishes it through `CorpusPublisher` unless a newer job has started since. A failed analysis leaves the last corpus in place.

Restoring a saved analysis reads the audio again but skips slicing and UMAP, so the map comes back exactly as saved. A superseded job stops early, because every step checks `shouldStop`.

### 2.3 Live engine

The live engine runs inside `processBlock`, which is declared `noexcept [[clang::nonblocking]]`: it never allocates, locks or waits. An **audio block** is the stretch of audio the host passes in one call. One block, in order:

1. `CorpusPublisher::BlockScope` loads the current corpus and keeps it alive until the block ends.
2. `SlicePlayer::beginBlock` takes the corpus, the crossfade and slice length, and the commands the message thread queued.
3. `runSamples` walks the block in time order. MIDI events due at a sample are handled first: a note-on that `NoteMappings` maps starts its slice. With live matching on, each input sample, mixed to mono, then goes into `LiveInput`.
4. When `LiveInput` completes a hop (256 samples at 44.1 kHz), `TargetAnalyser` describes the last 1024 samples. Above the input gate, `TargetMatcher` picks a slice and `SlicePlayer` starts it as a grain at that sample.
5. `SlicePlayer::endBlock` renders the rest of the block. The output holds only the grains and slices; the input is never passed through.

Because each sound starts at its own sample, the block size never changes when a sound is heard (section 6).

### 2.4 Output channels

The `AudioBuffer` goes back to the host. `AudioUIBridge` carries what was played to the editor through three `CommandFifo` queues: pucks, flashes and MIDI note events. A full queue drops what follows rather than block, which is what happens while no editor is open.

## 3. The editor

`KitCatAudioProcessorEditor` holds four views and the rules that connect them:

| Member | Job |
|---|---|
| `corpusBar` (`CorpusBar`) | load, analyse again, settings, the loader's status, and `PatchControls` to name, save and open patches |
| `parameterPanel` (`ParameterPanel`) | every parameter, in three sections shown one at a time from its `SectionBar`, with a resizable width |
| `corpusMap` (`CorpusMap`) | the map: one dot per slice, the live puck and flashes, mouse and keyboard playback |
| `keyboardBar` (`KeyboardBar`) | the keys, octave buttons, status, Learn, Unmap and Clear all |
| `mappingSession` (`MappingSession`) | the rules that turn clicks and received notes into edits of `noteMappings` |

The views hold no logic of their own; each reports gestures through callbacks the editor assigns. A slice picked on the map goes to `SlicePlayer` as a `Play` command. Clicks on the map and keys, and received MIDI notes, go to `MappingSession`, which returns a `Result` that the editor's `apply` shows. A key and a slice become a mapping whichever the user chooses first, and every edit is one undo step.

The editor's 60 Hz timer drains `AudioUIBridge`: pucks and flashes into the map, note events onto the keys and into `MappingSession::noteReceived`. The theme, the interface zoom and the generic components come from KitUI, the component library of the [JuceKit](https://github.com/EliBaumgardner/JuceKit) submodule; zoom and theme colour are saved per computer, not in the project.

## 4. How the parts talk

The threads never call into each other. Each crossing goes through an atomic, a lock-free queue, or `callAsync` from the worker thread.

<img src="media/architecture-dataflow.svg" alt="Data flow across the worker thread, the message thread, the lock-free hand-off and the audio thread" width="100%">

*Figure 2. The paths between the worker thread, the message thread and the audio thread.*

1. **Load to analysis.** `CorpusBar` calls `CorpusLoader`, which queues a job on the worker. The worker posts the finished `Result` back with `callAsync`.
2. **Analysis to sound.** `CorpusPublisher::publish` stores the new corpus behind an atomic pointer, and the next block loads it. The editor hands the map the same corpus.
3. **Settings to sound.** A parameter's raw value is an atomic that `processBlock` reads each block, whether the panel or host automation set it.
4. **Map or key to sound.** The editor pushes `Play` into `SlicePlayer`'s `commands` queue; `CorpusLoader` pushes `FadeOutAll` when a job starts.
5. **MIDI note to sound.** `processBlock` reads `NoteMappings::sliceFor` and starts the slice itself, at the note's sample in the block it arrived in.
6. **Mapping edits.** `NoteMappings` writes `MidiMappings` through `undoManager`; its listener updates the atomics `processBlock` reads and calls `onChanged`, which redraws the keys.
7. **Sound to screen.** `processBlock` pushes into `AudioUIBridge`, and the editor's timer drains it.

The audio thread never frees a corpus. `blockEpoch` is odd while a block runs. `publish` frees a replaced corpus at once when the epoch is even, and otherwise parks it until `collectRetired`, on the message thread, sees the block has ended. `CorpusPublisher`'s overview gives the details; the RealtimeSanitizer test enforces the rule (section 8).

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

`LiveMatchingTests` measures these at 44.1, 48 and 96 kHz with blocks of 64, 512 and 1000 samples.

- **Trigger:** a grain starts where the first hop after the input's onset completes: within 256 samples at 44.1 kHz (5.8 ms, 2.9 ms on average) at any host rate, plus a sample or two of resampling. Block size makes no difference.
- **Host:** add the audio interface's buffers. The plugin reports no latency of its own.
- **Matching:** the first grain is chosen from a 23 ms window that still holds mostly what came before the onset. The next three hops see more of the new sound.
- **Envelope:** a grain's Hann window reaches full level halfway through, 30 ms into a 60 ms grain. This is the largest part of the latency you hear.

## 7. Modules and layers

Kit-Cat is built from C++23 named modules with Homebrew's LLVM clang. Each module is one static library, and a library links only the libraries below it, so the compiler refuses an import against the direction.

| Module | Folder | Holds | Imports |
|---|---|---|---|
| `KitCat.Plugin` | `Source/Plugin/` | `KitCatPlugin` and `createPluginFilter` | `Editor`, `Processor`, `JuceInterface.h` |
| `KitCat.Editor` | `Source/Editor/` | the editor, `MappingSession` and the four views | `Processor`, `Analysis`, `JuceInterface.h` |
| `KitCat.Processor` | `Source/Processor/` | `KitCatAudioProcessor` and its four layers | `Analysis`, `JuceProcessor.h`, `FluCoMa.h` |
| `KitCat.Analysis` | `Source/Processor/Corpus/Analysis/` | what a corpus is and how it is made | `JuceProcessor.h`, `FluCoMa.h` |

No module includes a JUCE, KitUI or FluCoMa header. They come from three headers in `Source/Libraries/`, which JuceKit compiles once each as header units because a file imports them:

| Header | Holds | Imported by |
|---|---|---|
| `JuceProcessor.h` | JUCE's core, data, graphics, audio and audio-format modules and KitUI's `InterfaceIdentifiers` | the analysis and the processor |
| `JuceInterface.h` | everything in `JuceProcessor.h`, plus JUCE's interface modules and every KitUI header | the editor, the plugin and the tests |
| `FluCoMa.h` | the FluCoMa algorithms and Eigen headers Kit-Cat uses | the analysis, `TargetAnalyser` and their tests |

A file imports one with `import "Libraries/JuceProcessor.h";`. The import carries JUCE's macros (`jassert`) and constants (`juce::Colours`) as well as its declarations. The layer check holds a file to the library headers its imports reach, so a processor or analysis file that imports `JuceInterface.h` fails `SourceLayers`. The tests take Catch2 from `Tests/Support/Catch2.h` and CoreFoundation from `Tests/Support/System.h` the same way; nothing in `CMakeLists.txt` names a header unit. `FluCoMa.h` imports `JuceProcessor.h` before its includes: FluCoMa's FFT includes Apple's Accelerate, which reaches the same system headers JUCE does, and an include guard already set keeps them declared once.

`JuceKit.json` lists the modules, and the build finds each module's files by their module lines. The primary interface (`<Module>.cppm`) is `export import :Exports;`, a partition the build writes from the module's exported partitions. Adding a class is writing its `.cppm` and `.cpp`. The `.cpp` receives everything the module's `.cppm` files import, so it imports only what they do not supply, such as a header whose macros it uses, and `SourceLayers` reports a module import that repeats; a new test file under `Tests/Unit/` or `Tests/Integration/` is compiled by the next build.

`KitCatProbe` links only `KitCatAnalysis`, so it runs an analysis from the command line with no plugin, editor or audio code.

Inside the modules, no two folders may depend on each other, directly or through others. JuceKit's `CheckLayers.py` (ctest's `SourceLayers`) fails on such a cycle, and on a `Processor` folder that includes JUCE's interface modules or KitUI (`external` in the `"layers"` section of `JuceKit.json`). Two dependencies differ from the order of section 2: `Corpus` depends on `Document`'s `CorpusPath`, which `CorpusLoader` writes, and `Document` on `Playback`, because `Parameters` takes the slice length and crossfade ranges from `SlicePlayer`.

## 8. Tests

Catch2 unit tests, each checking one class, are in `Tests/Unit/`; integration tests, which run parts together through files, the message loop or `processBlock`, are in `Tests/Integration/`. Shared setup is the `KitCat.TestSupport` module in `Tests/Support/`.

| Test | Checks |
|---|---|
| `MatchingTests` | the KD-tree search against an exhaustive search; variation, the repetition penalty, a new corpus, an unmatchable corpus |
| `LiveMatchingTests` | grains answer a drum loop, never before the onset and within one hop, at three rates and three block sizes |
| `TargetAnalyserTests` | level and nearest note of sines, silence, and the live pitch step against FluCoMa's `YINFFT` |
| `SliceAnalysisTests` | settings ranges, granular and onset slicing, stopping, resampling and anti-aliasing, a changed file |
| `BridgeTests` | `CommandFifo` across two threads: order, drop count, exact capacity |
| `CorpusFileTests` | saving and loading an analysis, a moved folder, damaged or mismatched files, skipped files |
| `PatchTests` | a patch round trip of analysis, mappings and settings; unsaved changes; refused files; a new patch; untitled names; the recent list; the save button and the leave prompt |
| `CorpusLoaderTests` | publishing, a failed or superseded analysis, restoring a project, falling back to analysing again |
| `StateTests` | every parameter round trip, a version-1 state, bad values, a foreign state, undo, MIDI learn, the tail |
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
