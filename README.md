# Kit-Cat

Kit-Cat is a real-time audio mosaicing instrument: it rebuilds a live input out of short pieces of your own samples. You give it a folder of sounds and play or sing into it, and it plays the piece of those sounds that most resembles the input's timbre and pitch. A voice fed into a corpus of drum hits comes out as drum hits that rise and fall with the voice. Nothing of the input itself is heard.

It runs as a standalone app, an AU and a VST3, written in C++23 modules with [JUCE](https://juce.com/) and [FluCoMa](https://www.flucoma.org/).

## Building

Requires macOS, CMake 3.28 or later, Ninja, and Homebrew's LLVM with Clang 23 or later, since Kit-Cat is built from C++ modules, which Apple's compiler does not build. FluCoMa's dependencies download on the first configure.

```bash
brew install llvm ninja
git clone https://github.com/EliBaumgardner/Kit-Cat.git
cd Kit-Cat
git submodule update --init
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target KitCat_Standalone
```

The app lands in `build/KitCat_artefacts/Release/Standalone/`. `KitCat_AU` and `KitCat_VST3` also install into `~/Library/Audio/Plug-Ins`. Build `KitCat_Tests`, then run `ctest --test-dir build --parallel`.

Unit tests in `Tests/Unit/` check single parts on their own, such as the slice matcher, the live analyser and the map layout. Integration tests in `Tests/Integration/` check those parts working together, through corpus analysis, saved analysis files, patches and the plugin's audio processing.

The live engine runs on the audio thread without allocating, locking or waiting, which a RealtimeSanitizer test checks. [Documentation/Architecture.md](Documentation/Architecture.md) covers the threads, the matching, latency and tests, and [Documentation/Modules.md](Documentation/Modules.md) says what each part of the source code is for.

## How it works

1. **Analysis.** Loading a corpus cuts each file into slices, either at the start of each sound or as fixed-length grains. Each slice's timbre and pitch are measured, and the slices are laid out on a 2D map with similar sounds close together. This runs in the background and takes a few seconds. A file that cannot be read is left out, and the status line names it.
2. **Matching.** Every 5.8 ms, the last 23 ms of input is measured the same way, and one of the closest slices starts as a short grain. The grains overlap, so the output is continuous.
3. **The map.** Each slice is a dot, coloured by its position, so similar sounds share a colour. A puck marks where the live input lands and the dots that answer it flash. Dragging the mouse across the map plays the nearest dot, crossfading from one to the next. Scroll pans, pinch or Shift+scroll zooms around the cursor, and a double-click shows the whole map. With the map focused, the arrow keys move between dots and Return plays and selects one; screen readers announce the focused dot.
4. **The keyboard.** The keys along the bottom of the map can each be mapped to a dot. A mapped key plays that dot's slice, from the mouse or from a MIDI keyboard. See [Playing slices from keys](#playing-slices-from-keys).

Live input, the map and the keys can play at the same time.

## Getting started

1. Open the standalone app you built, in `build/KitCat_artefacts/Release/Standalone/`.
2. In **Options → Audio/MIDI Settings**, choose your microphone or interface as the input.
3. Click **Load a sample or a folder** and pick your samples. The dots appear when analysis finishes.
4. Set **Match live input** to **On** and make a sound.

Short, varied material makes the best corpus: drums, speech, textures, or an instrument played many ways. A single sustained note leaves little to choose from.

## Playing slices from keys

The keyboard along the bottom of the map has a key for each MIDI note. A key mapped to a dot plays that dot's slice, and a MIDI keyboard plays the same keys. A mapped key shows a small dot in its slice's colour. At first the keyboard shows C2 to C6. The two octave buttons beside the range shift the keys shown down or up by one octave. Mappings outside the range stay, and a MIDI note plays its slice whether or not its key is shown.

**Making a mapping.** Either way round works:

- Click a dot, then click a key or play a key on your MIDI keyboard.
- Click a key, then click a dot.

The status line beside the range says what happened. The key and the dot stay selected afterwards. Clicking another dot moves the selected key to it. While a dot is selected, clicking any other key maps that key to the dot as well, even a key that already plays another dot, so one dot can have several keys, but a key has only one dot. A MIDI note maps the same way, as long as no key is selected and **Learn** is on; turn **Learn** off to play mapped notes from a MIDI keyboard without mapping any.

**What a mapped key does.** It plays its slice from the start, at the loudness of the key's velocity. The slice plays to its end, or for **Slice length** if that is set, so letting go of the key does not stop it. Keys can sound together, the dot flashes, and the key lights while you hold it on a MIDI keyboard. With no dot selected, clicking a mapped key with the mouse plays it and selects its dot. Dragging across the keys plays each mapped key the mouse passes over and maps nothing.

**Unmapping.** Right-click a key to unmap it. **Unmap** unmaps the selected key; clicking a mapped dot selects the lowest key that plays it. **Clear all** unmaps every key.

**Undo.** Cmd+Z undoes a mapping, an unmapping or a settings change, and Cmd+Shift+Z redoes it.

**Slice numbers.** A mapping names a slice by its number in the corpus. If you load another corpus, or analyse again with different settings, each key keeps its number and may now play a different sound. Loading another corpus also clears the selected dot. Mappings are saved with the project and in patches.

## Settings

Analysis settings apply when you click **Analyse again with the current settings**; the others apply immediately. Every setting is a plugin parameter saved with the project; the live input and playback settings can also be automated from the host.

| Setting | What it does |
|---|---|
| **Analysis** | |
| Slicing mode | **Onset** cuts at the start of each sound. **Granular** cuts grains of a fixed length at a fixed spacing, for sustained material. |
| Onset threshold, Onset metric | How large a change starts a new slice, and which kind of change is measured. |
| Shortest slice (hops) | The minimum slice length, in steps of about 12 ms. |
| Grain size | In Granular mode, how long each grain is (5 to 2000 ms, 60 ms by default). |
| Grain hop | In Granular mode, how far apart grains start (5 to 2000 ms, 30 ms by default). |
| MFCC coefficients | How much detail the timbre measurement keeps. |
| Map neighbours, Map minimum distance | The map's shape: more neighbours keeps the overall layout, a smaller distance packs similar sounds tighter. |
| **Live input** | |
| Match live input | Turns matching on or off. |
| Input gate | Input below this level, in dB, plays nothing. |
| Pitch weight | 0 matches timbre only; 1 weighs pitch as much as possible. |
| Variation (Top-K) | How many of the closest slices to pick from at random. 1 always plays the closest. |
| Repetition penalty | How strongly to avoid slices from the last few grains. |
| **Playback** | |
| Crossfade | The fade between dots when playing the map with the mouse, and the fade in and out of a slice played from a key. |
| Slice length | How long each slice plays, counted from where it starts. 0 plays each slice to its own end. A longer time runs on into the rest of the file and stops at the end of the file. It applies to the map, to keys and to live input, where it sets the length of each grain. |

The settings button at the top right holds the theme colour and interface zoom, saved on this computer rather than in the project.

## Patches

A patch is a file holding everything Kit-Cat needs to come back as you left it: the analysis (the slices and the map), the key mappings, every setting and the colour presets. The patch controls at the top right, beside the settings button, work as SequenceTree's do:

- The name is the patch's file name. Click it to rename the patch; the file is renamed with it.
- The save button saves the patch to its file. It is lit only while there are unsaved changes.
- The arrow opens the patch menu: the six patches opened or saved most recently, then **open from finder...**, **save as...** and **new patch**, which starts again from the default settings with no corpus and no mappings.

New patches are saved in `~/Music/Kit-Cat/Patches`, with the `.kitcat` extension, as Untitled, Untitled (2) and so on. Opening another patch or starting a new one with unsaved changes asks first whether to save them, discard them or save them as another file; closing that dialog stays on the current patch.

A patch keeps the analysis, so opening it gives back the same map and the same slice numbers without analysing the corpus again, as long as the corpus files are still there. If they have changed, the corpus is analysed again and the status line says that mapped keys may now play other slices. A host project saves the same state, and the name of the patch it was on.
