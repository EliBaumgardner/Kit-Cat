# Kit-Cat architecture

This is the technical companion to the [README](../README.md). It goes through the program from the top down. First come the two objects everything hangs from, then the layers inside each, then the classes inside each layer. The later sections cover how the parts talk across threads, what comes from FluCoMa, latency, the modules and which folders may depend on which, and the tests.

## 1. The two roots

Every object in the program is owned, directly or through a chain of members, by one of two classes: `KitCatAudioProcessor` in `Source/Processor/` and `KitCatAudioProcessorEditor` in `Source/Editor/`:

| Root | Created by | Lifetime | Owns |
|---|---|---|---|
| `KitCatAudioProcessor` | the host (or the standalone wrapper), as `KitCatPlugin` | the whole plugin instance | everything the sound depends on: the settings, the note mappings, the corpus and its analysis, the live engine and the output channels |
| `KitCatAudioProcessorEditor` | `KitCatPlugin::createEditor` | only while the window is open | the views: the corpus bar, the parameter panel, the map and the keyboard bar, the `MappingSession` that turns their gestures into edits of the note mappings, and the window plumbing |

<img src="media/architecture-ownership.svg" alt="Ownership tree: the processor owns four layers (settings, corpus, live engine, output channels); the editor owns the views, the window plumbing and references into the processor" width="100%">

*Figure 1. What owns what. A box inside a box is a member its container owns.*

The split follows lifetime. Closing the window destroys the editor and nothing else, so the processor holds whatever playback, saving and analysis need. This is why `CorpusLoader` and `undoManager` are processor members even though only the interface starts an analysis or an edit: a restored state starts an analysis with no editor open, and its corpus still reaches the audio thread.

References run from the editor into the processor and never back. The editor takes the processor parts it uses by reference in its constructor (`audioUIBridge`, `corpusPublisher`, `slicePlayer`, `corpusLoader`, `noteMappings`, `undoManager`) and copies the `settings` and `colourPresets` `ValueTree` handles. It does not listen to `settings` (the parameter panel does, for its own controls). It learns about a finished analysis by listening to `CorpusLoader`'s change messages, about a change to the note mappings through `noteMappings.onChanged`, which it sets and clears, and about the live engine by polling the bridge.

## 2. The processor

`KitCatAudioProcessor`'s members fall into four layers. Each layer reads the one above it and is read by the one below it.

| Layer | Members | Folder | Thread |
|---|---|---|---|
| 1. Settings | `parameters`, `settings`, `colourPresets`, `undoManager`, `noteMappings` | `Source/Processor/Document/` | message; the parameters' raw values and `noteMappings.sliceFor` are also read on audio |
| 2. Corpus | `corpusLoader`, `corpusPublisher` | `Source/Processor/Corpus/`, with the analysis in `Source/Processor/Corpus/Analysis/` | analysed on a worker, published on message, read on audio |
| 3. Live engine | `liveInput`, `targetAnalyser`, `targetMatcher`, `slicePlayer` | `Source/Processor/Playback/` | audio |
| 4. Output channels | `audioUIBridge`, the `AudioBuffer` | `Source/Processor/Channels/` | written on audio, read elsewhere |

### 2.1 Settings

The settings are the state that is saved with a project.

- **`parameters`** is a `juce::AudioProcessorValueTreeState` built from `Parameters::createLayout`. `Parameters` (`Source/Processor/Document/Parameters`) is the one table of the sixteen numeric, choice and on-off settings: for each its `StateIdentifiers` key (also the parameter ID), the name a host shows, its range, default, decimal places and suffix, and whether a host may automate it. The analysis settings are not automatable, because they take effect only at the next analysis; the live matching and playback settings are.
- **`settings`** is `parameters.state`, a `ValueTree` of type `KitCatState`. Each parameter's value is the `value` property of its `PARAM` child (found by `getChildWithProperty` on `Parameters::idProperty`), which `ParameterPanel` edits through `undoManager`; the value tree state passes the change to the parameter and tells the host. The tree's own properties are `CorpusPath`, `MidiMappings` and `MidiLearn`, which are not parameters.
- **`colourPresets`** holds the theme presets of ArsNovaUI's settings menu.
- **`noteMappings`** (`NoteMappings`) is the table of which slice each of the 128 MIDI notes plays. `map`, `unmapNote`, `unmapSlice` and `clear` write the `MidiMappings` property of `settings` through `undoManager`, as text of `note:slice` pairs in ascending note order, for example `60:4,64:9`. Its listener on `settings` parses that text into 128 private atomics, read through `sliceFor`, and then calls `onChanged`. A pair whose note is outside 0 to 127, or whose slice is not a plain number from 0 to `maximumSlice`, is skipped. An edit, an undo, a redo and a restored state all reach the table through that one listener. A mapping names a slice by its index in the corpus that was loaded when it was made, so loading another corpus leaves the table as it was. `isLearnEnabled` and `setLearnEnabled` read and write `MidiLearn`, whether a played note maps to the selected slice.
- `getStateInformation` writes `parameters.copyState()`, with `StateVersion` (2), `AnalysisData` (the published corpus's analysis as JSON, `CorpusLoader::savedAnalysis`) and `colourPresets` as a child. `setStateInformation` refuses anything that is not a `KitCatState` tree. `restoreParameters`, which a host may call on any thread, sets each parameter from its saved `PARAM` child, or from the flat property a version-1 state kept it in, falling back to the default for a value that is missing, not a number or not finite, and clamping it to the range. `restoreProperties`, on the message thread (posted there with `callAsync` when the host calls from another), copies `CorpusPath`, `MidiMappings` and `MidiLearn`, keeps the current `colourPresets` when the saved state has none, clears the undo history and calls `corpusLoader.restore` with `AnalysisData`.

The processor listens to `settings` only to call `updateHostDisplay` when `CorpusPath`, `MidiMappings` or `MidiLearn` changes, so the host marks the project as changed; parameters notify the host themselves. `getTailLengthSeconds` is the longest sound a note can start (the slice length, or else the longest slice in the corpus) plus the fade.

### 2.2 Corpus

The audio thread cannot wait for an analysis, and it cannot read a corpus that is still being built. This layer analyses on a worker thread and hands the audio thread only finished corpora.

- **`CorpusLoader`** starts the jobs. `analyse(file)`, `loadAnalysis` and `saveAnalysis` are what the corpus bar calls (Analyse again passes `CorpusPath` to `analyse`), and `restore` reopens a project's saved analysis, analysing `CorpusPath` again with a notice in the status when the saved one no longer matches its audio. `startJob` reads the analysis parameters into a fresh `CorpusAnalysis` (`readSettings`, with a fixed map seed so the same corpus and settings give the same map), fades out whatever is playing, cancels the job in progress and queues the new one on its one-thread `analysisPool`. The job catches any exception, which JUCE's pool would otherwise swallow, and reports it as an error. The job runs in `runJob`, which catches any exception. When a job finishes, `MessageManager::callAsync` brings the `Result` back to the message thread (`finishJob`). Only the newest request (`latestRequest`) is published; an older one that finishes late is dropped. A successful result is published (`publishCorpus`), its JSON kept for the saved state, its `source` written to `CorpusPath`, and `onPublished` called; a failed one leaves the last corpus and `CorpusPath` alone. The public `statusText` and `state` (`Idle` / `Analysing`) are what the corpus bar and the map show; the status names any file that was left out because it could not be read.
- **`CorpusAnalysis`** turns a file or a folder into a `Result`, in the order `analyse` runs it:
  0. `settingsError` refuses any setting outside the range the steps accept, before a file is read. `findAudioFiles` walks the folder without following a symlink cycle, skips hidden and `._` files, and keeps each real file once.
  1. `SliceAnalysis` reads each file to mono in blocks, filters it with an 8th-order Butterworth low-pass (`LowPassFilter`, forwards and backwards) when its rate is above 44.1 kHz, resamples it to 44.1 kHz (`lowerRate`), runs a `FrameAnalyser` over every frame (FluCoMa's STFT, mel bands, DCT, YIN and onset detection, set up once per file), and cuts it into slices, at detected onsets or as grains of `grainSizeMilliseconds` every `grainHopMilliseconds`. Each slice keeps its mean MFCCs and a confidence-weighted YIN pitch. A file that cannot be read is left out and listed in `skippedFiles`.
  2. `layOutMap` standardises the MFCCs (`standardisedDescriptors`) and runs `MapLayout::train`, a UMAP layout, to give each slice a 2D position.
  3. `finish` fills `index`, a `CorpusIndex`: the MFCC means and deviations, the standardised MFCCs, each slice's pitch as a fractional MIDI note, and a KD-tree over coefficients 1 and up, all public members. Its `search`, which fills a `CandidateList`, is the allocation-free *k*-nearest search the matcher uses. `search` and `standardise` are templates over the caller's array sizes and the distance: the `CorpusIndex` partition declares them and the `CorpusIndexSearch` partition defines them, and `TargetMatcher.cpp`, their one caller, instantiates them.
  4. `finish` then runs `validate`, which checks the finished result: file and slice counts, slice bounds inside their file's audio, finite values, coefficients from 2 to 40 and positions inside 0 to 1.

  `load` reads a saved analysis instead (refusing a file over 256 MB), and `fromJson` checks its version and corpus rate, re-reads each file's audio, refusing one whose length has changed, runs `finish`, and keeps the saved map. `save` and `toJson` write one. `shouldStop` is checked between files, on every analysis frame, on every point of the UMAP neighbour graph and on every UMAP epoch, so closing Kit-Cat or starting a newer job waits only for the step in progress.
- **`CorpusPublisher`** owns the corpus the audio thread reads: `published` (the `shared_ptr` the message thread keeps) and `currentCorpus`, an atomic raw pointer to the same `Result`. `publish` stamps the new corpus with a `generation`, swaps both, and frees the old one, or parks it until `collectRetired` finds the block that might read it has ended. See *How the parts talk* for how it frees without ever making the audio thread free.

### 2.3 Live engine

The live engine runs entirely inside `processBlock`, which is declared `noexcept [[clang::nonblocking]]`:

- **`LiveInput`** takes the mono input one sample at a time and resamples it to the corpus rate, 44.1 kHz, with an anti-alias low-pass first when the host rate is higher, into a ring of 2048 samples. Every 256 output samples (`LiveInput::hopSize`, one hop) `push` reports a hop, and `window` copies the last 1024 (`LiveInput::windowSize`) in order. So the analysis sees the same 23 ms window every 5.8 ms whatever the host rate is. `reset` fills the ring with silence and restarts the hop count, so the first hop after live matching is turned on comes 256 samples later.
- **`TargetAnalyser`** describes one window: level, MFCCs (FluCoMa's STFT, mel bands and DCT), and pitch with its confidence. The pitch step is a port of FluCoMa's `YINFFT` onto buffers allocated in `prepare`, which checks and clamps its arguments. `prepare` takes a `TargetAnalyser::Settings` (rate, window, hop, bands, coefficients). The processor prepares it at 44.1 kHz for `maximumCoefficients` (40), so the live window has every coefficient a corpus can have whatever the analysis settings are.
- **`TargetMatcher`** finds the *k* nearest slices through `CorpusIndex::search`, with the pitch weight, repetition penalty and *k* passed in a `TargetMatcher::Settings`. Distance is MFCC distance blended with pitch distance (`pitchWeight`), and slices it chose recently are penalised (`repetitionPenalty`); the recent slices are forgotten when the corpus `generation` changes. It picks one of the *k* at random, weighted by closeness. It finds nothing in a corpus at another rate or with more coefficients than `TargetAnalyser::maximumCoefficients`.
- **`SlicePlayer`** plays the corpus audio: 24 `Slot`s, each a slice (from the map or a mapped MIDI note) or a grain (from the live engine). A block is `beginBlock`, any number of `start` calls, then `endBlock`. `beginBlock` clears every slot when the corpus `generation` has changed, so no slot reads a corpus that has gone, sets the fade, the playback speed (44.1 kHz over the host rate) and the slice length, and takes the `Command`s (`Play`, `FadeOutAll`) the message thread queued in its public `commands` FIFO; every command fades out the slices playing, so mouse playback is monophonic. `start(SlotKind, slice, gain, sample)` first renders the block up to `sample`, then starts the sound there, so each sound begins at its own sample. A grain is Hann-windowed over its whole length, counted in host samples so it lasts as long in time at any rate; a slice fades in and out over the crossfade and plays to its end, or for the slice length. When every slot is busy, `start` takes over a slot of its own kind while any is playing, so live grains never cut off a slice a MIDI note started, and the slot it takes fades out over 3 ms in a release slot rather than stopping. Rendering runs in chunks of 256 samples; in each, overlapping grains are divided by the sum of their windows when that is above 1, so dense grains keep the level of one. `endBlock` renders the rest of the block. The output is written over the buffer, never added to it.

One block, in order:

1. `CorpusPublisher::BlockScope` calls `beginBlock()`, which makes `blockEpoch` odd and loads the current corpus. Its destructor calls `endBlock()`.
2. When live matching has just been turned on, `liveInput.reset()`. When it has just been turned off, one inactive puck goes to the bridge.
3. `SlicePlayer::beginBlock` with the corpus, the crossfade and the slice length read from the parameters.
4. With live matching on, the block is walked one sample at a time. MIDI events due at that sample are handled first. Then the input channels are mixed to mono and pushed into `liveInput`, before the player has rendered over that sample. When a hop completes, `analyseLiveHop` runs `TargetAnalyser::processFrame` on the window; above the input gate, `TargetMatcher::match` picks a slice, `SlicePlayer::start` starts it as a grain at that sample, at a level that follows the input's, and the bridge gets a flash and a puck at its map position. Below the gate, the bridge gets an inactive puck.
5. Without live matching, the MIDI events are handled in order. `handleMidiEvent` reads the raw bytes (a `MidiMessage` would allocate for a long one) and ignores anything but a three-byte note-on or note-off with data bytes below 128; a note-on with velocity 0 is a note-off. For a note-on, `noteMappings.sliceFor` gives the slice; if the corpus has it, `SlicePlayer::start` starts it as a slice at the event's sample with the velocity as gain, and the bridge gets a flash. Every note-on and note-off also goes to the bridge as a note event. A note-off stops nothing.
6. `SlicePlayer::endBlock` renders the rest of the block, so the buffer holds only the grains and slices.

### 2.4 Output channels

- **The `AudioBuffer`** goes back to the host, holding only the grains and slices.
- **`AudioUIBridge`** is the only channel from audio to screen: three `CommandFifo`s of plain structs, `pucks` (`LivePuck`: position, level, active), `flashes` (`SliceFlash`) and `midiNotes` (`MidiNoteEvent`: note number, velocity, and `kind`, `NoteKind::NoteOn` or `NoteOff`). A `CommandFifo` is a single-producer, single-consumer `juce::AbstractFifo` that holds exactly its capacity, 64. When it is full `push` returns false and counts the drop instead of blocking; `takeDroppedCount` reads and clears the count.

## 3. The editor

`KitCatAudioProcessorEditor` builds its children in its constructor and sets its `lookAndFeel` on itself, so JUCE hands it to every child:

| Member | Folder | Job |
|---|---|---|
| `corpusBar` (`CorpusBar`) | `Source/Editor/` | Load, Analyse again, Save, Load analysis, Settings, and the loader's status text |
| `parameterPanel` (`ParameterPanel`) | `Source/Editor/` | every parameter, in three sections, with a `PanelResizer` for its width |
| `corpusMap` (`CorpusMap`) | `Source/Editor/` | the map: one dot per slice, the live puck and the flashes, mouse and keyboard playback and the selected slice |
| `keyboardBar` (`KeyboardBar`) | `Source/Editor/` | the octave buttons and range, a status line, Learn, Unmap and Clear all, and the keys, which show mapped, selected and pressed notes |
| `mappingSession` (`MappingSession`) | `Source/Editor/` | the rules that turn clicks on the map and the keys and received notes into edits of `noteMappings` |
| `lookAndFeel`, `interfaceSettings`, `workspace`, `scaledView`, `settingsLauncher`, `fileChooser` | ArsNovaUI, JUCE | theme, the per-computer interface settings, interface zoom, the settings pop-up, file dialogs |

The editor is a `ChangeListener` on `CorpusLoader` and a `Timer` at 60 Hz. `changeListenerCallback` (`showCorpus`) hands the map `corpusPublisher.published` through `showCorpus`, freezes the map while an analysis runs, tells `mappingSession` how many slices the corpus has, and redraws the mapped keys (`showMappings`). `timerCallback` drains the puck and flash FIFOs into the map and the note FIFO onto the keyboard: each note event lights or releases a key, and each note-on goes to `mappingSession.noteReceived`. When a note event was dropped, every key is released first, so none stays lit. The constructor sets up the theme, zoom and window limits in `configureInterface`, then `wireComponents` (with `wireCorpusBar` and `wireKeyboardBar`) connects the map, the keys and the bar's buttons to `mappingSession` through `apply`, and sets `noteMappings.onChanged` to `showMappings`; the destructor clears it. `keyPressed` takes Cmd+Z and Cmd+Shift+Z for undo and redo.

### 3.1 `CorpusMap`

The map is a component that holds the published corpus by `shared_ptr`, so the corpus it draws lives as long as it does. Each slice is a dot, coloured by its position. `setLivePuck` and `flashSlice` take what the timer drained, and `updateFlashes` fades the flashes each frame. Pressing or dragging the mouse plays the nearest dot through `onSlicePicked`, which the editor connects to `slicePlayer.commands`. Pressing a dot also calls `onSliceSelected`; the selected slice is drawn as a ring and set only through `showSelection`, which the editor calls with the session's choice. `showCorpus` takes the corpus and its `MapState`; `state`, `selectedSlice` and `focusedSlice` are public. `sliceColour` gives a slice's colour, which the dots and the keyboard's mapped-key markers share. Every dot, the pick radius and the puck go through one transform, `mapToScreen`, which ends in the pan and zoom (`view`). Scroll pans, pinch or Shift+scroll zooms around the cursor, and a double-click shows the whole map. The arrow keys move a focus ring to the nearest slice in that direction and Return or Space presses it; the accessibility handler offers a press action and reads the focused slice's file and time as its value. While the state is `Frozen` (an analysis is running) the dots turn grey, a spinner shows, and neither the mouse nor the keys play anything.

### 3.2 Bars and panels

`CorpusBar` and `ParameterPanel` derive from ArsNovaUI's `Bar` and are built from its generic components (`ButtonPane`, `ItemSelector`, `LabeledEditor`, `CaptionLabel`). `CorpusBar` holds only callbacks (`onLoad`, `onAnalyse`, `onSaveAnalysis`, `onLoadAnalysis`, `onSettings`), which the editor assigns. `ParameterPanel` edits the parameters, which is why the editor imports `Parameters` from `KitCat.Processor`: each value editor is bound to its parameter's `PARAM` child, with the range, decimals and suffix from `Parameters`, and the selectors and the live matching switch write that child's `value` and listen to it, so every control follows an undo, an automation move or a restored state.

`KeyboardBar` is a `Bar` too. It holds the keys (ArsNovaUI's `PianoKeyboard`), a status line, an octave pane, a range label and the Learn, Unmap and Clear all buttons. Its only logic is its own: the octave buttons shift the keys by a whole octave, and each is disabled when a whole octave more does not fit in MIDI's 0 to 127. A press on a key calls `onKeyPressed(note, KeyGesture::Pressed)`; each key a drag reaches afterwards calls it with `KeyGesture::Dragged`. It tells the two apart with a mouse listener on the keys, which relies on JUCE calling a component's own mouse handler before its listeners: the keyboard reports the pressed key before the listener marks the press as begun. The editor draws the selection through `showSelection`, and mappings, pressed keys and status straight into its public children: `pianoKeyboard`, `statusLabel`, `learnButton` and `unmapButton`.

### 3.3 `MappingSession`

`MappingSession` is the one place that decides what a gesture does to the note mappings. It holds no widgets: it holds references to `noteMappings` and `undoManager`, the selected key and slice (the public `selectedKey` and `selectedSlice`), and the corpus's slice count. Each function returns a `Result` (what happened, the note and slice involved, and which slice to play and flash), which the editor's `apply` shows: the status text (`describe`), the selected key and slice, whether Unmap is enabled, and a `Play` command and a flash when the result names a slice. Every edit begins its own undo transaction.

- A click on a dot calls `sliceSelected`. With a key selected, that key is mapped to the slice. Otherwise the slice's lowest key, if it has one, is selected.
- A press on a key calls `keyPressed(note, KeyGesture::Pressed)`. With a slice selected and another key pressed, the key is mapped to the slice and the slice plays. Otherwise a mapped key plays its slice and selects it, and an unmapped key is selected to wait for a dot. A key reached by dragging calls `keyPressed(note, KeyGesture::Dragged)`, which only plays a mapped key and changes nothing.
- A right-click on a key calls `keyRightClicked`, which unmaps the key if it is mapped.
- A received note-on, drained from `midiNotes`, calls `noteReceived`. With learn on, a slice selected and no key selected, the note is mapped to the slice. Otherwise a mapped note selects its key and slice. It never plays, because `processBlock` already has.
- The bar's Unmap and Clear all buttons call `unmapSelection` and `clearAll`.
- `corpusChanged` takes the new slice count and drops the selected slice, so a slice index from the old corpus is never mapped. A slice outside the corpus can be neither selected nor mapped.

Every mapping goes through `NoteMappings`, whose `onChanged` calls the editor's `showMappings`. That redraws the keys' mapped markers from `sliceFor`, coloured by `CorpusMap::sliceColour` (or the muted text colour for a slice the corpus does not have), so an undo, a redo and a restored state show on the keyboard like an edit does.

### 3.4 ArsNovaUI

The theme (`Theme`, `CustomLookAndFeel`), `ScaledView`, `Bar`, the settings menu and the generic components come from the [ArsNovaUI](https://github.com/EliBaumgardner/ArsNovaUI) submodule in `External/ArsNovaUI`, in `namespace ArsNovaUI`. The interface zoom and theme colour are saved in `interfaceSettings`, on this computer rather than in the project.

## 4. How the parts talk

The threads never call into each other. Each crossing goes through an atomic, a lock-free FIFO, or `callAsync` from the worker thread, shown as the bands in figure 2.

<img src="media/architecture-dataflow.svg" alt="Data flow across the worker thread, the message thread, the lock-free hand-off and the audio thread" width="100%">

*Figure 2. The paths between the worker thread, the message thread and the audio thread.*

1. **Load → analysis.** `CorpusBar` calls `CorpusLoader`, whose `startJob` queues the job on `analysisPool`. The worker runs `CorpusAnalysis` through `SliceAnalysis`, `MapLayout::train` and `finish`, then posts the finished `Result` back with `callAsync`.
2. **Analysis → sound.** On the message thread, `CorpusPublisher::publish` stores the new `currentCorpus`, and the next block's `beginBlock` loads it. `CorpusLoader`'s change message tells the editor, which hands the map the same corpus.
3. **Settings → sound.** `ParameterPanel` writes a parameter's `PARAM` child; the value tree state sets the parameter, whose raw value is an atomic `processBlock` reads each block. A host's automation reaches the same atomic directly.
4. **Map → sound.** The mouse on `CorpusMap` pushes a `Play` command into `SlicePlayer`'s `commands` FIFO. `CorpusLoader` pushes `FadeOutAll` the same way when a job starts.
5. **Sound → screen.** `processBlock` pushes a puck and a flash into `AudioUIBridge` for each grain, a flash for each mapped MIDI note-on, and a note event for every note-on and note-off. The editor's 60 Hz timer drains the three FIFOs: pucks and flashes into `CorpusMap`, note events onto the keys of `KeyboardBar` and, for a note-on, into `MappingSession::noteReceived`. With no editor open, the FIFOs fill and drop.
6. **Key or MIDI note to sound.** A click on a mapped key goes through `MappingSession::keyPressed`, and the editor pushes `Play` into `slicePlayer.commands`, the same path as the map. A MIDI note-on arrives in `processBlock`, which reads `noteMappings.sliceFor` and calls `SlicePlayer::start` itself, so the slice starts in the block the note arrived in, at the note's sample position.
7. **Editing a mapping.** `MappingSession` calls `NoteMappings`, which writes the `MidiMappings` property of `settings` through `undoManager`. The listener on `settings` parses the text into the table, which `processBlock` reads with atomic loads, and calls `onChanged`, which redraws the keyboard on the message thread. Undo, redo and `setStateInformation` change the same property and take the same path.

Memory is reclaimed without the audio thread freeing anything. `blockEpoch` is odd while a block runs. When `publish` replaces a corpus it reads the epoch: if it is even, the old corpus is freed on the spot; if it is odd, it is parked in `retiredCorpora` with the epoch it was retired at. `collectRetired`, on the message thread, frees each parked corpus once the epoch has moved past that block, and says whether any is still parked; `CorpusLoader` calls it after each publish and, while one is parked, from a 100 ms timer, so a replaced corpus and its audio never wait for the next analysis. Both sides are `seq_cst`, which rules out a block loading the old pointer after the publisher read an even epoch. A RealtimeSanitizer build enforces this (section 8).

## 5. What FluCoMa does, and what is written here

| From [FluCoMa](https://www.flucoma.org/) (`flucoma-core`, BSD-3) | Written for Kit-Cat |
|---|---|
| STFT, mel filterbank, DCT (MFCCs) | Live analysis: streaming resampler to 44.1 kHz, ring buffer, hop scheduling, input gate |
| Onset detection and segmentation | The live YIN-FFT pitch step: a port of FluCoMa's `YINFFT` onto buffers allocated ahead of time (FluCoMa's own version allocates on every frame), tested identical to it |
| YIN-FFT pitch (offline analysis) | KD-tree build and an allocation-free k-nearest search that stays exact under the blended timbre/pitch distance (`CorpusIndex`) |
| Standardisation, normalisation | Matching distance, weighted random choice among the best *k*, repetition penalty |
| KD-tree and spectral embedding inside the UMAP layout | The UMAP layout's training: a port of FluCoMa's `UMAP::train` that can be stopped part-way (FluCoMa's runs to the end once started), tested identical to it |
| | Grain player: overlapping slots, interpolated playback, Hann window from a lookup table, sample-accurate starts, overlap normalisation, release fades |
| | The anti-alias low-pass used when reading a file and when resampling live input |
| | Epoch-guarded corpus publisher, lock-free audio-to-UI bridge |
| | Corpus loading, analysis save and load (JSON), the interface and the map, MIDI note mapping |

## 6. Latency

These figures are measured by `LiveMatchingTests.cpp`, which feeds a tone into `processBlock` at 44.1, 48 and 96 kHz with blocks of 64, 512 and 1000 samples, and finds the first output sample.

- **Trigger:** a grain starts at the sample where the first hop after the input's onset completes. That is 0 to 256 samples at 44.1 kHz later (at most 5.8 ms, 2.9 ms on average) at any host rate, plus a sample or two of the live resampler. The block size makes no difference, because each grain starts at its own sample within the block.
- **Host:** add the audio interface's input and output buffers. The plugin reports no extra latency to the host.
- **Matching:** the first grain is chosen from a 1024-sample window (23 ms) that still holds mostly what came before the onset. The next three hops see more and more of the new sound.
- **Envelope:** a grain is Hann-windowed over its whole length, so it reaches full level halfway through. For a 60 ms grain that is 30 ms after it starts, and it is the largest part of the latency you hear.

## 7. Modules, folders and dependency direction

Kit-Cat is built from C++ named modules, in C++23, compiled by Homebrew's LLVM clang (`cmake/LLVMToolchain.cmake`, the default toolchain on macOS), as SequenceTree is. Each layer is one module and one static library. A class is a partition: its interface in `<Class>.cppm` (`export module KitCat.Processor:SlicePlayer;`) and its definitions in `<Class>.cpp`, an implementation unit (`module KitCat.Processor;`). Each module's primary interface, `<Module>.cppm`, re-exports its partitions. Units use `import std;`, and FluCoMa's headers, and the JUCE headers whose macros a unit needs (`Libraries/JuceMacros.h` for `jassert`), go in the unit's global module fragment, since macros never cross an import.

| Module | Library | Folder | What it holds | Imports |
|---|---|---|---|---|
| `KitCat.Plugin` | `KitCatPlugin` | `Source/Plugin/` | `KitCatPlugin`, the processor with its editor, and `createPluginFilter` | `Editor`, `Processor`, `Interface` |
| `KitCat.Editor` | `KitCatEditor` | `Source/Editor/` | `KitCatAudioProcessorEditor`, `MappingSession`, and the views: `CorpusBar`, `ParameterPanel`, `CorpusMap`, `KeyboardBar` | `Processor`, `Analysis`, `Interface` |
| `KitCat.Interface` | `KitCatInterface` | `Source/Libraries/Interface/` | JUCE's interface modules and every ArsNovaUI header | `Libraries` |
| `KitCat.Processor` | `KitCatProcessor` | `Source/Processor/` | `KitCatAudioProcessor` and its four layers, each a folder of partitions | `Analysis`, `Libraries` |
| `KitCat.Analysis` | `KitCatAnalysis` | `Source/Processor/Corpus/Analysis/` | `SliceAnalysis`, `FrameAnalyser`, `LowPassFilter`, `MapLayout`, `CorpusIndex`, `CorpusIndexSearch`, `CorpusAnalysis`: what a corpus is and how it is made | `Libraries` |
| `KitCat.Libraries` | `KitCatLibraries` | `Source/Libraries/` | JUCE's core, event, data, graphics and audio modules, and ArsNovaUI's `InterfaceIdentifiers` | nothing |

`KitCat.Libraries` and `KitCat.Interface` are written by `cmake/GenerateLibraryModules.py`, which reads the JUCE and ArsNovaUI headers with libclang and exports their names; it is run again after moving either submodule, with a build tree's `compile_commands.json` (`python3 cmake/GenerateLibraryModules.py --build-dir cmake-build-debug`). A partition imports one of them instead of including JUCE, so JUCE's headers are parsed once. JUCE and ArsNovaUI are compiled once, into the plugin target `KitCat`; the module libraries see JUCE's headers through `KitCatJuceHeaders` and compile with the plugin target's definitions, and `KitCatProbe` and the tests compile JUCE themselves with those same definitions.

A library links only the libraries below it, so the compiler refuses an import against the direction. `KitCatAudioProcessor` never names the editor: on its own it has none, and `KitCatPlugin`, which the host creates, derives from it and adds `createEditor`. `KitCatProbe` links `KitCatAnalysis` and no other Kit-Cat library, so it runs an analysis from the command line with no plugin, editor or audio code.

Inside `KitCat.Processor` the folders keep the processor's layers:

| Folder | What it holds | Imports from |
|---|---|---|
| `Source/Processor/` | `KitCatAudioProcessor`, which owns every layer below | every `Processor` folder below |
| `Source/Processor/Corpus/` | layer 2: `CorpusLoader`, which runs an analysis on a worker, and `CorpusPublisher`, which hands the result to the audio thread | `Document`, `Playback`, `Channels`, `Corpus/Analysis` |
| `Source/Processor/Document/` | layer 1: `StateIdentifiers`, `Parameters`, `NoteMappings`, the saved state | `Playback`, `Corpus/Analysis` |
| `Source/Processor/Playback/` | layer 3: `LiveInput`, `TargetAnalyser`, `TargetMatcher`, `SlicePlayer`, the audio thread | `Channels`, `Corpus/Analysis` |
| `Source/Processor/Channels/` | layer 4: `AudioUIBridge` and `CommandFifo`, the lock-free channels out of the audio thread | nothing |

`cmake/layers.json` ranks every folder under `Source/`, highest first: `Plugin`, `Editor`, `Libraries/Interface`, `Probe`, `Processor`, `Processor/Corpus`, `Processor/Document`, `Processor/Playback`, `Processor/Channels`, `Processor/Corpus/Analysis`, `Libraries`. `cmake/CheckLayers.py` (from SequenceTree) reads every unit's includes, partition imports (`import :SlicePlayer;`) and module imports, and fails when a folder depends on one ranked at or above it, when the folders form a cycle, when a folder is missing from the ranks, or when a `Processor` folder includes JUCE's interface modules or ArsNovaUI; ctest runs it as `KitCat_Layering`. The ranks differ from the order of section 2's layers in two places, both for a reason in the code: `Corpus` sits above `Document` because `CorpusLoader` writes `CorpusPath`, and `Document` above `Playback` because `Parameters` takes the slice length and crossfade ranges from `SlicePlayer`. The editor's six classes all serve one window and share no subsystem large enough for a folder, so they stay together; `MappingSession` holds no widgets, so the keyboard bar and the map meet only in the editor.

The libraries Kit-Cat builds on (JUCE, FluCoMa's `flucoma-core`, ArsNovaUI and Catch2) are submodules in `External/`, outside `Source/` and the layering check. FluCoMa's `DistanceFuncs.hpp` defines a function outside a class without `inline`, so it may be included in one unit of a program only: `MapLayout` never includes it, and `MapLayoutTests`, through `UMAP.hpp`, is that unit.

## 8. Tests

The tests use [Catch2](https://github.com/catchorg/Catch2) v3 and live in `Tests/`. Unit tests, each checking one class on its own, are in `Tests/Unit/`. Integration tests, which run several parts together through files, the message loop or `processBlock`, are in `Tests/Integration/`. Shared setup is in `Tests/Support/`: `JuceTestMain.cpp`, the main function; `TestCorpus`, which builds a synthetic corpus so matching and playback can be tested without running the full analysis; `TestAudioFiles`, a temporary folder, a WAV writer, a sine and a level meter; and `TestProcessor`, which sets parameters the way a host does and runs the message loop until a condition holds. `TestCorpus`, `TestAudioFiles` and `TestProcessor` are the partitions of the `KitCat.TestSupport` module, which the tests import with the modules they test.

| Test | What it checks |
|---|---|
| `MatchingTests` | The KD-tree search returns the same slice as an exhaustive search over 2,000 slices, at pitch weights 0, 0.5 and 0.9, with the reference distance written out on its own. A variation above one spreads one frame's matches over several slices; the repetition penalty moves a repeated frame off the slice it just played; a new corpus clears the slices it remembers; and a corpus at another rate or with no index finds nothing. |
| `LiveMatchingTests` | A drum loop analysed as a corpus answers the same drums with grains. A grain never starts before the input that triggered it, and always within one hop of it, at host rates of 44.1, 48 and 96 kHz and block sizes of 64, 512 and 1000. Switching live matching off sends the map an inactive puck. |
| `TargetAnalyserTests` | Sines at 220, 440 and 880 Hz are read at the right level and nearest note. Silence gives no level and no note. The live pitch step matches FluCoMa's `YINFFT` on 200 frames of harmonic tones with noise. Computing 20 MFCCs gives the same first 13 as computing 13. |
| `SliceAnalysisTests` | Default settings are accepted and each out-of-range one refused. Granular slicing cuts a second into the right number of grains with the right pitch; onset slicing finds each burst of a burst train; a stopped analysis says so. A 48 kHz file is resampled to the same length in time and level, a 30 kHz tone in a 96 kHz file is filtered out rather than folding back, and a file whose length has changed is refused before it is read. |
| `BridgeTests` | A producer thread pushes 200,000 commands through a `CommandFifo`. They arrive in order and untorn, and every refused push is counted. A `CommandFifo` holds exactly its capacity. |
| `CorpusFileTests` | A saved analysis still loads after its whole corpus folder has moved. A saved analysis with another corpus rate, an infinite value, a slice past its file's end, a missing file or too few slices is refused, and so is a damaged or missing file. The folder scan skips hidden and `._` files, and analysis leaves out and names a file it cannot read. Settings out of range are refused before any file is read. An audio file with no samples gives no slices. |
| `CorpusLoaderTests` | An analysed folder is published, its path recorded and its analysis kept for the saved state. A failed analysis keeps the last corpus and its path. A newer request supersedes one still running. A restored project reopens its saved analysis with the same map, and one whose saved analysis cannot be reopened is analysed again with a notice. Saving with nothing analysed writes nothing. |
| `StateTests` | Every parameter survives saving and restoring. A version-1 state, with settings as properties, is read into the parameters. Unreadable or out-of-range values fall back to the default or the nearest allowed value, and a state that is not Kit-Cat's changes nothing. An edit through a parameter's `PARAM` child reaches the parameter and is undone with it. MIDI learn survives saving. The tail covers the longest sound plus its fade. |
| `MapLayoutTests` | The ported UMAP training places 60 random points exactly where FluCoMa's `UMAP::train` does for the same seed, and returns no positions when asked to stop before, during or after building its neighbour graph. |
| `MappingSessionTests` | Mapping a key after a dot and a dot after a key; a second key mapped to the selected dot; dragging across the keys plays mapped keys and maps nothing; a new corpus drops the selected slice; a slice outside the corpus can be neither selected nor mapped; a mapped key shows and plays its slice; right-click unmaps and undo restores; learn on and off; Clear all; and sample names counted from one without overflow. |
| `MidiMappingTests` | `NoteMappings` starts empty, writes `note:slice` text in ascending note order, unmaps one note, every note of a slice or all notes, gives back the lowest note of a slice, takes a mapping back and returns it on undo and redo, survives saving and restoring a state, skips malformed pairs (a note above 127, a negative, non-numeric or too large slice, no colon), and calls `onChanged` once for a change. A note-on for a mapped note makes sound, a flash and a note event, starting at its own sample; for an unmapped note or one mapped to a slice the corpus lacks, only the note event. A note-on with velocity 0 is a note-off, and program changes and system exclusive messages are ignored. It also checks ArsNovaUI's `PianoKeyboard`. |
| `PlaybackTests` | When every slot is busy, a new grain takes over a grain and a new slice takes over a slice, leaving the other kind playing. A sound starts at its own sample. A `Play` command replaces the slice before it; `FadeOutAll` fades over the crossfade. A slice length plays past the slice into its file. A grain lasts as long in time at 96 kHz. Overlapping grains stay at the level of one. A new corpus generation silences every slot. A corpus replaced during a block stays alive until the block ends and is freed at the next collection, and one replaced between blocks is freed at once. |
| `RealtimeTests` | 600 blocks of live matching, MIDI notes with system exclusive messages, mouse playback, parameter changes (including live matching on and off, the crossfade and the slice length) and a corpus swap, run under RealtimeSanitizer. Any allocation, lock or blocking call in `processBlock` aborts the test with a stack trace. Built only with `KITCAT_REALTIME_SANITIZER`. |
| `CorpusMapTests` | The map wants keyboard focus; the first arrow key focuses the selected slice, or slice 0; each arrow moves to the nearest slice in its direction and stays put when there is none; Return and Space press the focused slice; nothing is pressed with no focus or while the map is frozen; Cmd+Z, letters and Tab are passed on; a new corpus clears the focus; the accessibility value names the focused slice and the press action presses it. |
| `EditorWiringTests` | Builds the editor as a host does but never puts it on the desktop, so no window opens, and checks that its wiring turns the mapping gestures into edits, selections and sound. A dot or a button is clicked through its own `mouseDown` and `mouseUp`; a key goes in through the keyboard bar's `onKeyPressed` and `onKeyRightClicked`; Cmd+Z goes to the editor's `keyPressed`. A key then a dot maps and plays; a dot then two keys maps both; dragging onto a mapped key plays it without mapping or selecting; right-click unmaps, Cmd+Z restores and Cmd+Shift+Z redoes; Unmap is enabled only with a mapping to remove; Learn toggles learn; a new corpus drops the selected dot; and the map's arrows and Return map the selected key. |
| `KitCat_Layering` | No source folder imports or includes one ranked at or above it, the folders form no cycle, every folder is in the ranks, and no `Processor` folder includes JUCE's interface modules or ArsNovaUI (section 7). |

```bash
cmake --build build --target KitCat_Tests
ctest --test-dir build --output-on-failure
```

The RealtimeSanitizer test is built in its own build directory, with the same Homebrew `llvm` every build uses:

```bash
cmake -B build-rtsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKITCAT_REALTIME_SANITIZER=ON
cmake --build build-rtsan --target KitCat_RealtimeTests && build-rtsan/KitCat_RealtimeTests
```

Three more build options exist for checking. `KITCAT_ADDRESS_SANITIZER` builds everything with AddressSanitizer and UndefinedBehaviorSanitizer. `KITCAT_WARNINGS_AS_ERRORS` turns warnings in Kit-Cat's own sources into errors. `KITCAT_FUNCTION_EFFECTS` warns wherever `processBlock` calls a function not marked `[[clang::nonblocking]]`; JUCE marks none of its own, so it is a list to read rather than a gate. Sanitizer builds never install the plugin. CI builds every format with warnings as errors, runs the tests, validates the Audio Unit with `auval`, and runs the RealtimeSanitizer and AddressSanitizer tests in jobs of their own.

`CorpusMapTests` and `EditorWiringTests` check the interface's keyboard navigation and mapping gestures without opening a window. Two things are left to a check by hand in a host: which component JUCE sends a click or key to, and the keyboard bar telling a pressed key from one a drag reaches, which rests on JUCE calling a component's own mouse handler before its listeners. Drawing and layout are also checked by eye.
