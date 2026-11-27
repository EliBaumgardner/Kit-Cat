# Kit-Cat architecture

This is the technical companion to the [README](../README.md). It goes through the program from the top down. First come the two objects everything hangs from, then the layers inside each, then the classes inside each layer. The later sections cover how the parts talk across threads, what comes from FluCoMa, latency, which folders may depend on which, and the tests.

## 1. The two roots

Every object in the program is owned, directly or through a chain of members, by one of two classes in `Source/Plugin/`:

| Root | Created by | Lifetime | Owns |
|---|---|---|---|
| `KitCatAudioProcessor` | the host (or the standalone wrapper) | the whole plugin instance | everything the sound depends on: the settings, the note mappings, the corpus and its analysis, the live engine and the output channels |
| `KitCatAudioProcessorEditor` | `KitCatAudioProcessor::createEditor` | only while the window is open | the views: the corpus bar, the parameter panel, the map and the keyboard bar, the `NoteMapper` that edits the note mappings from them, and the window plumbing |

<img src="media/architecture-ownership.svg" alt="Ownership tree: the processor owns four layers (settings, corpus, live engine, output channels); the editor owns the views, the window plumbing and references into the processor" width="100%">

*Figure 1. What owns what. A box inside a box is a member its container owns.*

The split follows lifetime. Closing the window destroys the editor and nothing else, so the processor holds whatever playback, saving and analysis need. This is why `CorpusLoader` and `undoManager` are processor members even though only the interface starts an analysis or an edit: a restored state starts an analysis with no editor open, and its corpus still reaches the audio thread.

References run from the editor into the processor and never back. The editor takes the processor parts it uses by reference in its constructor (`audioUIBridge`, `corpusPublisher`, `slicePlayer`, `corpusLoader`, `noteMappings`, `undoManager`) and copies the `settings` and `colourPresets` `ValueTree` handles. It does not listen to `settings`. It learns about a finished analysis by listening to `CorpusLoader`'s change messages, about a change to the note mappings through `noteMappings.onChanged`, which it sets and clears, and about the live engine by polling the bridge.

## 2. The processor

`KitCatAudioProcessor`'s members fall into four layers. Each layer reads the one above it and is read by the one below it.

| Layer | Members | Folder | Thread |
|---|---|---|---|
| 1. Settings | `settings`, `colourPresets`, `undoManager`, `noteMappings` | `Source/Plugin/` | message; `noteMappings.slices` is also read on audio |
| 2. Corpus | `corpusLoader`, `corpusPublisher` | `Source/Plugin/`, `Source/Analysis/`, `Source/Audio/` | analysed on a worker, published on message, read on audio |
| 3. Live engine | `targetAnalyser`, `targetMatcher`, `slicePlayer`, the input buffers and the live-setting atomics | `Source/Audio/` | audio |
| 4. Output channels | `audioUIBridge`, the `AudioBuffer` | `Source/Audio/` | written on audio, read elsewhere |

### 2.1 Settings

The settings are the state that is saved with a project.

- **`settings`** is one `ValueTree` of type `KitCatState` holding every setting and the corpus path. Its keys are in `StateIdentifiers`. `ParameterPanel` edits it through `undoManager`.
- **`colourPresets`** holds the theme presets of ArsNovaUI's settings menu.
- **`noteMappings`** (`NoteMappings`) is the table of which slice each of the 128 MIDI notes plays. `map`, `unmapNote`, `unmapSlice` and `clear` write the `MidiMappings` property of `settings` through `undoManager`, as text of `note:slice` pairs in ascending note order, for example `60:4,64:9`. Its listener on `settings` parses that text into `slices`, 128 atomics that `processBlock` reads, and then calls `onChanged`. An edit, an undo, a redo and a restored state all reach `slices` through that one listener. A mapping names a slice by its index in the corpus that was loaded when it was made, so loading another corpus leaves the table as it was.
- `getStateInformation` writes `settings`, which includes `MidiMappings`, with `colourPresets` as a child. `setStateInformation` copies the properties back, keeps the current `colourPresets` when the saved state has none, clears the undo history and calls `corpusLoader.analyse()`, so a reopened project analyses its corpus again from the saved path.

The processor is a `ValueTree::Listener` on `settings`. `valueTreePropertyChanged` stores each live setting in the atomic the audio thread reads: `liveMatchingEnabled`, `inputGateThresholdDb`, `pitchWeight`, `candidateCount`, `repetitionPenalty`, and `SlicePlayer`'s `fadeSeconds` and `lengthSeconds`. The analysis settings stay in the tree until the next analysis reads them. `noteMappings` is a second listener on `settings` and handles `MidiMappings`.

### 2.2 Corpus

The audio thread cannot wait for an analysis, and it cannot read a corpus that is still being built. This layer analyses on a worker thread and hands the audio thread only finished corpora.

- **`CorpusLoader`** starts the jobs. `analyse`, `loadAnalysis` and `saveAnalysis` are what the corpus bar calls. `startJob` reads the analysis settings into a fresh `CorpusAnalysis` (`readSettings`), fades out whatever is playing, cancels the job in progress and queues the new one on its one-thread `analysisPool`. When a job finishes, `MessageManager::callAsync` brings the `Result` back to the message thread. Only the newest request (`latestRequest`) is published; an older one that finishes late is dropped. `statusText` and `state` (`Idle` / `Analysing`) are what the corpus bar and the map show.
- **`CorpusAnalysis`** turns a file or a folder into a `Result`, in the order `analyse` runs it:
  1. `SliceAnalysis` reads each file to mono at 44.1 kHz and cuts it into slices, at detected onsets or as 60 ms grains every 30 ms. Each slice keeps its mean MFCCs and a confidence-weighted YIN pitch.
  2. `layOutMap` standardises the MFCCs and runs `MapLayout::train`, a UMAP layout, to give each slice a 2D position.
  3. `buildIndex` builds a KD-tree over the standardised MFCCs and stores each slice's pitch as a fractional MIDI note.

  `load` reads a saved analysis instead and runs `buildIndex` on it, and `save` writes one as JSON. `shouldStop` is checked between files, on every analysis frame, on every point of the UMAP neighbour graph and on every UMAP epoch, so closing Kit-Cat or starting a newer job waits only for the step in progress.
- **`CorpusPublisher`** owns the corpus the audio thread reads: `publishedCorpus` (the `shared_ptr` the message thread keeps) and `currentCorpus`, an atomic raw pointer to the same `Result`. `publish` stamps the new corpus with a `generation`, swaps both, and frees the old one. See *How the parts talk* for how it frees without ever making the audio thread free.

### 2.3 Live engine

The live engine runs entirely inside `processBlock`, which is declared `noexcept [[clang::nonblocking]]`:

- **The input buffers.** Each input sample is mixed to mono into `inputRingBuffer` (4096 samples). Every 256 samples (`TargetAnalyser::defaultHopSize`, one hop) the last 1024 (`TargetAnalyser::defaultWindowSize`) are copied into `inputWindow`.
- **`TargetAnalyser`** describes one window: level, MFCCs (FluCoMa's STFT, mel bands and DCT), and pitch with its confidence. The pitch step is a port of FluCoMa's `YINFFT` onto buffers allocated in `prepare`. The processor prepares it for `maximumCoefficients`, so the live window has every coefficient a corpus can have whatever the analysis settings are.
- **`TargetMatcher`** finds the *k* nearest slices in the corpus's KD-tree. Distance is MFCC distance blended with pitch distance (`pitchWeight`), and slices in `recentSlices` are penalised (`repetitionPenalty`). It picks one of the *k* at random, weighted by closeness. It compares as many coefficients as the corpus has, and finds nothing in a corpus with more than `TargetAnalyser::maximumCoefficients`, which a saved analysis edited by hand can have.
- **`SlicePlayer`** plays the corpus audio: 24 `Slot`s, each a slice (from the map or a mapped MIDI note) or a grain (from the live engine). `start(SlotKind, ...)` starts either kind at a sample within the block: a grain is Hann-windowed and starts where the hop ended, and a slice fades in and out over `fadeSeconds` (never less than one sample) and plays at the gain it is given. When every slot is busy, `start` takes over a slot of its own kind while any is playing, so live grains never cut off a slice a MIDI note started: for a grain the one playing longest, for a slice the one with the lowest fade gain. `push` queues a `Command` (`Play`, `FadeOutAll`) from the message thread into its `commandFifo`, which `render` takes at the top of each block. `checkGeneration` clears every slot when the corpus's `generation` has changed, so no slot reads a corpus that has gone.

One block, in order:

1. `CorpusPublisher::BlockScope` calls `beginBlock()`, which makes `blockEpoch` odd and loads the current corpus. Its destructor calls `endBlock()`.
2. `SlicePlayer::checkGeneration` clears every slot if this corpus is not the one the slots were started under.
3. For each MIDI note-on, `noteMappings.slices` gives the slice the note plays. If there is one and a corpus is loaded, `SlicePlayer::start` starts it as a slice with the note's velocity as its gain, at the event's sample position, and the bridge gets a flash for the slice. Every note-on and note-off also goes to the bridge as a note event. A note-off stops nothing: the slice plays to its end.
4. With live matching on, each input sample goes into the ring buffer, and each completed hop runs `TargetAnalyser::processFrame`.
5. Above the input gate, `TargetMatcher::match` picks a slice, `SlicePlayer::start` starts it as a grain at a level that follows the input's, and the bridge gets a flash for the slice and a puck at its map position. Below the gate, the bridge gets an inactive puck.
6. The buffer is cleared, so nothing of the input is heard, and `SlicePlayer::render` mixes every playing slot into it.

### 2.4 Output channels

- **The `AudioBuffer`** goes back to the host, holding only the grains and slices.
- **`AudioUIBridge`** is the only channel from audio to screen: three `CommandFifo`s of plain structs, `puckFifo` (`LivePuck`: position, level, active), `flashFifo` (`SliceFlash`) and `midiFifo` (`MidiNoteEvent`: note number, velocity, note-on or note-off). A `CommandFifo` is a single-producer, single-consumer `juce::AbstractFifo` of 64 entries. When it is full it drops the command and sets `overflowed` instead of blocking.

## 3. The editor

`KitCatAudioProcessorEditor` builds its children in its constructor and sets its `lookAndFeel` on itself, so JUCE hands it to every child:

| Member | Folder | Job |
|---|---|---|
| `corpusBar` (`CorpusBar`) | `Source/UI/` | Load, Analyse again, Save, Load analysis, Settings, and the loader's status text |
| `parameterPanel` (`ParameterPanel`) | `Source/UI/` | every setting, in three sections, with a `PanelResizer` for its width |
| `corpusMap` (`CorpusMap`) | `Source/Map/` | the map: one dot per slice, the live puck and the flashes, mouse playback and the selected slice |
| `keyboardBar` (`KeyboardBar`) | `Source/UI/` | the octave buttons and range, a status line, Unmap and Clear all, and `pianoKeyboard`, the keys, which show mapped, selected and pressed notes |
| `noteMapper` (`NoteMapper`) | `Source/Plugin/` | the rules that edit `noteMappings` from clicks on the map and the keys and from received notes |
| `lookAndFeel`, `interfaceSettings`, `workspace`, `scaledView`, `settingsLauncher`, `fileChooser` | ArsNovaUI, JUCE | theme, the per-computer interface settings, interface zoom, the settings pop-up, file dialogs |

The editor is a `ChangeListener` on `CorpusLoader` and a `Timer` at 60 Hz. `changeListenerCallback` hands the map `corpusPublisher.publishedCorpus`, freezes the map while an analysis runs and has `noteMapper` mark the mapped keys. `timerCallback` drains the puck and flash FIFOs into the map and the note FIFO onto the keyboard: each note event lights or releases a key, and each note-on goes to `noteMapper.noteReceived`. The constructor connects the map, the keys and the bar's buttons to `noteMapper`, and sets `noteMappings.onChanged` to `noteMapper.showMappings`; the destructor clears it.

### 3.1 `CorpusMap`

The map is a component that holds the published corpus by `shared_ptr`, so the corpus it draws lives as long as it does. Each slice is a dot, coloured by its position. `setLivePuck` and `flashSlice` take what the timer drained, and `updateFlashes` fades the flashes each frame. Pressing or dragging the mouse plays the nearest dot through `onSlicePicked`, which the editor connects to `SlicePlayer::push`. Pressing a dot also sets `selectedSlice`, a public member the map draws as a ring, and calls `onSliceSelected`, which the editor connects to `NoteMapper::sliceSelected`; `NoteMapper` reads and sets `selectedSlice` too. `sliceColour` gives a slice's colour, which the dots and the keyboard's mapped-key markers share. Scroll pans, pinch or Shift+scroll zooms around the cursor (`viewTransform`, `zoom`), and a double-click shows the whole map. `state` is `Frozen` while an analysis runs: the dots turn grey, a spinner shows, and the mouse plays nothing.

### 3.2 Bars and panels

`CorpusBar` and `ParameterPanel` derive from ArsNovaUI's `Bar` and are built from its generic components (`ButtonPane`, `ItemSelector`, `LabeledEditor`, `CaptionLabel`). `CorpusBar` holds only callbacks (`onLoad`, `onAnalyse`, `onSaveAnalysis`, `onLoadAnalysis`, `onSettings`), which the editor assigns. `ParameterPanel` writes straight into `settings`, and listens to it so its selectors follow an undo or a restored state.

`KeyboardBar` is a `Bar` too. It holds `pianoKeyboard` (ArsNovaUI's `PianoKeyboard`), `statusLabel`, an octave pane, a range label and `actionsPane` with `unmapButton` and Clear all. Only the octave buttons do anything of their own, shifting `pianoKeyboard`'s range by 12 notes and updating the range label. Unmap and Clear all call `onUnmapClicked` and `onClearAllClicked`, which the editor assigns, as it does the callbacks of `pianoKeyboard`. `NoteMapper` writes `statusLabel`, enables `unmapButton` and sets which keys are selected and mapped.

### 3.3 `NoteMapper`

`NoteMapper` is the one place that decides what a gesture does to the note mappings. It is not a component: it holds references to `noteMappings`, `keyboardBar`, `corpusMap` and `slicePlayer`, and runs on the message thread. The editor connects each gesture to one of its functions:

- A click on a dot (`CorpusMap::onSliceSelected`) calls `sliceSelected`. With a key selected on the bar, that key is mapped to the slice. Otherwise the slice's key, if it has one, is selected.
- A click on a key (`onNoteClicked`) calls `keyClicked`. With a slice selected on the map, the key is mapped to it and the slice plays through `SlicePlayer::push`, unless the key is already the selected one. Otherwise a mapped key plays its slice, flashes it and selects it, and an unmapped key is selected to wait for a dot.
- A right-click on a key (`onNoteRightClicked`) calls `keyRightClicked`, which unmaps the key if it is mapped.
- A received note-on, drained from `midiFifo`, calls `noteReceived`. With a slice selected and no key selected, the note is mapped to the slice. Otherwise a mapped note selects its key and slice. It never plays, because `processBlock` already has.
- The bar's Unmap and Clear all buttons call `unmapSelection` and `clearAll`.

Every mapping goes through `NoteMappings`, whose `onChanged` calls `showMappings`. That redraws the keys' mapped markers from `slices`, coloured by `CorpusMap::sliceColour`, so an undo, a redo and a restored state show on the keyboard like an edit does.

### 3.4 ArsNovaUI

The theme (`Theme`, `CustomLookAndFeel`), `ScaledView`, `Bar`, the settings menu and the generic components come from the [ArsNovaUI](https://github.com/EliBaumgardner/ArsNovaUI) submodule, in `namespace ArsNovaUI`. The interface zoom and theme colour are saved in `interfaceSettings`, on this computer rather than in the project.

## 4. How the parts talk

The threads never call into each other. Each crossing goes through an atomic, a lock-free FIFO, or `callAsync` from the worker thread, shown as the bands in figure 2.

<img src="media/architecture-dataflow.svg" alt="Data flow across the worker thread, the message thread, the lock-free hand-off and the audio thread" width="100%">

*Figure 2. The paths between the worker thread, the message thread and the audio thread.*

1. **Load → analysis.** `CorpusBar` calls `CorpusLoader`, whose `startJob` queues the job on `analysisPool`. The worker runs `CorpusAnalysis` through `SliceAnalysis`, `MapLayout::train` and `buildIndex`, then posts the finished `Result` back with `callAsync`.
2. **Analysis → sound.** On the message thread, `CorpusPublisher::publish` stores the new `currentCorpus`, and the next block's `beginBlock` loads it. `CorpusLoader`'s change message tells the editor, which hands the map the same corpus.
3. **Settings → sound.** `ParameterPanel` writes `settings`. The processor's `valueTreePropertyChanged` stores each live setting in its atomic, and `processBlock` loads them each block.
4. **Map → sound.** The mouse on `CorpusMap` calls `SlicePlayer::push`, a `Play` command into `commandFifo`. `CorpusLoader` pushes `FadeOutAll` the same way when a job starts.
5. **Sound → screen.** `processBlock` pushes a puck and a flash into `AudioUIBridge` for each grain, a flash for each mapped MIDI note-on, and a note event for every note-on and note-off. The editor's 60 Hz timer drains the three FIFOs: pucks and flashes into `CorpusMap`, note events onto the keys of `KeyboardBar` and, for a note-on, into `NoteMapper::noteReceived`. With no editor open, the FIFOs fill and drop.
6. **Key or MIDI note to sound.** A click on a mapped key calls `NoteMapper::keyClicked`, which pushes `Play` through `SlicePlayer::push`, the same path as the map. A MIDI note-on arrives in `processBlock`, which reads `noteMappings.slices` and calls `SlicePlayer::start` itself, so the slice starts in the block the note arrived in, at the note's sample position.
7. **Editing a mapping.** `NoteMapper` calls `NoteMappings`, which writes the `MidiMappings` property of `settings` through `undoManager`. The listener on `settings` parses the text into `slices`, which `processBlock` loads with atomic reads, and calls `onChanged`, which redraws the keyboard on the message thread. Undo, redo and `setStateInformation` change the same property and take the same path.

Memory is reclaimed without the audio thread freeing anything. `blockEpoch` is odd while a block runs. When `publish` replaces a corpus it reads the epoch: if it is even, the old corpus is freed on the spot; if it is odd, it is parked in `retiredCorpora`, and `publish` starts a timer that frees it on the message thread once the epoch has moved on, so a replaced corpus and its audio never wait for the next analysis. Both sides are `seq_cst`, which rules out a block loading the old pointer after the publisher read an even epoch. A RealtimeSanitizer build enforces this (section 8).

## 5. What FluCoMa does, and what is written here

| From [FluCoMa](https://www.flucoma.org/) (`flucoma-core`, BSD-3) | Written for Kit-Cat |
|---|---|
| STFT, mel filterbank, DCT (MFCCs) | Live analysis: ring buffer, hop scheduling, input gate |
| Onset detection and segmentation | The live YIN-FFT pitch step: a port of FluCoMa's `YINFFT` onto buffers allocated ahead of time (FluCoMa's own version allocates on every frame), tested identical to it |
| YIN-FFT pitch (offline analysis) | KD-tree build and an allocation-free k-nearest search that stays exact under the blended timbre/pitch distance |
| Standardisation, normalisation | Matching distance, weighted random choice among the best *k*, repetition penalty |
| KD-tree and spectral embedding inside the UMAP layout | The UMAP layout's training: a port of FluCoMa's `UMAP::train` that can be stopped part-way (FluCoMa's runs to the end once started), tested identical to it |
| | Grain player: overlapping slots, interpolated playback, Hann window from a lookup table, sample-accurate starts |
| | Epoch-guarded corpus publisher, lock-free audio-to-UI bridge |
| | Corpus loading, analysis save and load (JSON), the interface and the map, MIDI note mapping |

## 6. Latency

These figures are measured by `LiveMatchingTests.cpp`, which feeds a tone into `processBlock` and finds the first output sample.

- **Trigger:** a grain starts at the end of the first hop after the input's onset. That is 0–256 samples later: at most 5.8 ms at 44.1 kHz, 2.9 ms on average. In the test, the onset fell 44 samples into a hop and the grain started 212 samples after it.
- **Host:** add the audio interface's input and output buffers. The plugin reports no extra latency to the host.
- **Matching:** the first grain is chosen from a 1024-sample window (23 ms) that still holds mostly what came before the onset. The next three hops see more and more of the new sound.
- **Envelope:** a grain is Hann-windowed over its whole length, so it reaches full level halfway through. For a 60 ms grain that is 30 ms after it starts, and it is the largest part of the latency you hear.

## 7. Folders and dependency direction

| Folder | Layer | Includes from |
|---|---|---|
| `Source/Analysis/` | `SliceAnalysis`, `MapLayout`, `CorpusAnalysis` | nothing (JUCE and FluCoMa only) |
| `Source/Audio/` | the live engine, the publisher and the bridge | `Analysis` |
| `Source/Map/` | `CorpusMap` | `Analysis` |
| `Source/UI/` | `CorpusBar`, `ParameterPanel`, `KeyboardBar` | nothing |
| `Source/Plugin/` | the two roots, `CorpusLoader`, `NoteMappings`, `NoteMapper`, `StateIdentifiers` | everything |
| `Source/Probe/` | `KitCatProbe`, a command-line run of the analysis | `Analysis` |

The lower rows depend on the upper ones. The one exception is `ParameterPanel.cpp`, which includes `Plugin/StateIdentifiers.h` for the settings keys. `Plugin/NoteMapper.h` includes `Audio/SlicePlayer.h`, `Map/CorpusMap.h`, `Plugin/NoteMappings.h` and `UI/KeyboardBar.h`, which is how the keyboard bar and the map, two folders that do not include each other, meet in one class; `NoteMappings.h` includes only `Plugin/StateIdentifiers.h`. Of the folders, only `Map`, `UI` and `Plugin` also include headers from the ArsNovaUI submodule. `KitCatProbe` compiles only `Source/Analysis/` and `ProbeMain.cpp`, so it runs an analysis from the command line without the plugin.

## 8. Tests

The tests use [Catch2](https://github.com/catchorg/Catch2) v3 and live in `Tests/`. Unit tests, each checking one class on its own, are in `Tests/Unit/` (`MatchingTests`, `TargetAnalyserTests`, `BridgeTests`, `MapLayoutTests`, `MidiMappingTests`, `PlaybackTests`). Integration tests, which run several parts together through files or `processBlock`, are in `Tests/Integration/` (`LiveMatchingTests`, `CorpusFileTests`, `RealtimeTests`). `TestMain` and `TestCorpus` stay at the top of `Tests/` for both. `TestCorpus` builds a synthetic corpus, so matching and playback can be tested without running the full analysis.

| Test | What it checks |
|---|---|
| `MatchingTests` | The KD-tree search returns the same slice as an exhaustive search over 2,000 slices, at pitch weights 0, 0.5 and 0.9. The exhaustive reference computes its distance on its own, from the formula. |
| `LiveMatchingTests` | A grain never starts before the input that triggered it, and always starts within one hop of it. Switching live matching off sends the map an inactive puck. |
| `TargetAnalyserTests` | Sines at 220, 440 and 880 Hz are read at the right level and nearest note. Silence gives no level and no note. The live pitch step matches FluCoMa's `YINFFT` on 200 frames of harmonic tones with noise. Computing 20 MFCCs gives the same first 13 as computing 13. |
| `BridgeTests` | A producer thread pushes 200,000 commands through a `CommandFifo`. They arrive in order and untorn, and anything dropped is flagged. |
| `CorpusFileTests` | A saved analysis still loads after its whole corpus folder has moved. An audio file with no samples gives no slices. |
| `MapLayoutTests` | The ported UMAP training places 60 random points exactly where FluCoMa's `UMAP::train` does for the same seed, and returns no positions when asked to stop before, during or after building its neighbour graph. |
| `MidiMappingTests` | `NoteMappings` starts empty, writes `note:slice` text such as `60:4,64:9` in ascending note order, unmaps one note, every note of a slice or all notes, gives back the lowest note of a slice, takes a mapping back and returns it on undo and redo, survives saving and restoring a state (and a restored state without colour presets keeps the processor's), skips malformed pairs, and calls `onChanged` once for a change that alters the table. A note-on for a mapped note makes sound, a flash and a note event, and for an unmapped note only the note event. It also checks the black keys, note names, octave shift, marker and selection state of ArsNovaUI's `PianoKeyboard`. |
| `PlaybackTests` | When every `SlicePlayer` slot is busy, a new grain takes over a grain and a new slice takes over a slice, leaving the other kind playing. A corpus replaced while a block runs is freed after the block ends, with no later publish. |
| `RealtimeTests` | 600 blocks of live matching, mouse playback, parameter changes and a corpus swap, run under RealtimeSanitizer. Any allocation, lock or blocking call in `processBlock` aborts the test with a stack trace. Built only with `KITCAT_REALTIME_SANITIZER`. |

```bash
cmake --build build --target KitCat_Tests
ctest --test-dir build --output-on-failure
```

The RealtimeSanitizer build needs upstream clang 20 or later, because Apple clang doesn't ship it. Use Homebrew's `llvm` in its own build directory:

```bash
cmake -B build-rtsan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=/opt/homebrew/opt/llvm/bin/clang \
  -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ \
  -DKITCAT_REALTIME_SANITIZER=ON
cmake --build build-rtsan --target KitCat_RealtimeTests && build-rtsan/KitCat_RealtimeTests
```

The interface and plugin-format behaviour are checked by hand in a host.
