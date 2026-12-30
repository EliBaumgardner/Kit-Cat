# Kit-Cat

Kit-Cat rebuilds live sound from your own recordings. Load a folder of drum hits and sing into the input. You hear the drums follow your voice as Kit-Cat chooses short pieces with a similar tone and pitch. The microphone guides playback. Only the recordings reach the output.

You can also explore those sounds on a map or assign them to MIDI keys. All three ways of playing can sound together.

It runs as a standalone app, an AU and a VST3, written in C++23 modules with [JUCE](https://juce.com/) and [FluCoMa](https://www.flucoma.org/).

## Building

Kit-Cat builds on macOS and Linux with LLVM's Clang 23 or later, CMake 3.28 or later, Ninja and Python 3.9 or later. Windows has not been tried. FluCoMa's dependencies download on the first configure.

```bash
git clone https://github.com/EliBaumgardner/Kit-Cat.git
cd Kit-Cat
git submodule update --init
```

### macOS

Install the Xcode command line tools, then LLVM and Ninja from Homebrew. Kit-Cat is built from C++ modules, which Apple's compiler does not build, so the build uses Homebrew's LLVM without further settings.

```bash
brew install llvm ninja
cmake -B cmake-build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build-release --target KitCat_Standalone
```

The app lands in `cmake-build-release/KitCat_artefacts/Release/Standalone/`. `KitCat_AU` and `KitCat_VST3` also install into `~/Library/Audio/Plug-Ins`.

### Linux

The commands are for Ubuntu 26.04. They install Clang 23 and its C++ library from LLVM's apt repository, then build the standalone app. `g++` is in the list because JUCE builds its own helper tool with the system's default compiler.

```bash
curl -fsSL https://apt.llvm.org/llvm.sh -o llvm.sh
sudo bash llvm.sh 23
sudo apt-get install -y cmake python3 g++ clang-tools-23 libc++-23-dev libc++abi-23-dev ninja-build \
  libasound2-dev libjack-jackd2-dev libfontconfig1-dev libfreetype6-dev libx11-dev libxcomposite-dev \
  libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev
cmake -B cmake-build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build-release --target KitCat_Standalone
```

The app is `cmake-build-release/KitCat_artefacts/Release/Standalone/Kit-Cat`. `KitCat_VST3` also installs into `~/.vst3`. The AU is a macOS format.

### Tests

Build `KitCat_Tests`, then run `ctest --test-dir cmake-build-release --parallel`. On Linux one test, of the patch save button, fails for now: the loop the tests run does not yet deliver queued messages there, and the app itself is not affected.

Unit tests in `Tests/Unit/` check single parts on their own, such as the slice matcher, the live analyser and the map layout. Integration tests in `Tests/Integration/` check those parts working together, through corpus analysis, saved analysis files, patches and the plugin's audio processing.

The live engine runs on the audio thread without allocating, locking or waiting, which a RealtimeSanitizer test checks. [Documentation/Architecture.md](Documentation/Architecture.md) covers the threads, the matching, latency and tests, and [Documentation/Modules.md](Documentation/Modules.md) says what each part of the source code is for.

## How it works

The recordings you load form a **corpus**. Kit-Cat analyses them in the background, cutting each file into playable sections called **slices**. It can follow the attacks of individual sounds or cut at regular intervals through sustained material. If a file cannot be read, the status line names it.

**Live input** chooses slices by sound. About every 6 ms, Kit-Cat compares the latest 23 ms of input with the slices. Above the input gate it plays a short grain from a close match. Overlapping grains turn those choices into a continuous sound. Increase **Variation** to hear more alternatives for the same input.

**The map** shows a dot for each slice. Similar sounds tend to sit near each other. A marker follows the live matches and the chosen dots flash. Click a dot to play and select it. Drag across other dots to hear them without changing the selection. Scroll to pan, pinch or use Shift+scroll to zoom around the pointer, and double-click to see the whole map. The arrow keys move focus and Return or Space plays and selects the focused slice.

**The keyboard** lets you return to a sound by assigning its dot to a key. The on-screen piano and incoming MIDI notes use the same [assignments](#playing-slices-from-keys).

## Getting started

1. Open the standalone app you built, in `cmake-build-release/KitCat_artefacts/Release/Standalone/`.
2. In **Audio/MIDI Settings** under **Options**, choose your microphone or interface as the input.
3. Click **Load a sample or a folder** and pick your samples. The dots appear when analysis finishes.
4. Set **Match live input** to **On** and make a sound.

Try a mix of drum hits, spoken syllables or different ways of playing one instrument. A single sustained note leaves little to choose from.

## Playing slices from keys

Each MIDI key can play one slice. Several keys can share the same slice. A coloured dot marks each assigned key. The octave buttons change the range you see without changing what a MIDI keyboard can play.

**Assign a sound with the mouse.** Click a dot and then a key, or click a key and then a dot. The status line confirms the assignment. The pair stays selected. Clicking a different dot changes what the selected key plays. Clicking a different key assigns the selected dot to that key, replacing any previous assignment.

**Learn from MIDI.** With the editor open and **Learn** on, select an unassigned dot so that no key is selected. Play a MIDI note to assign it. If that note already played another sound, you may hear the old sound on this press. Play the note again to hear the new assignment. Turn Learn off to play without making assignments.

**Listen without editing.** Drag across the on-screen keys to hear existing assignments. An incoming MIDI note starts its slice at the note's velocity. Letting go turns off the key highlight. The sound continues to the end of its slice or the duration set by **Slice length**.

**Remove an assignment.** Right-click a key, or select it and click **Unmap**. Selecting a mapped dot with no key selected highlights the lowest key that plays it. **Clear all** removes every assignment.

**Undo.** Cmd+Z on macOS, or Ctrl+Z on Linux, undoes a mapping, an unmapping or a settings change. The same keys with Shift redo it.

**Slice numbers.** A mapping names a slice by its number in the corpus. If you load another corpus, or analyse again with different settings, each key keeps its number and may now play a different sound. Loading another corpus also clears the selected dot. Mappings are saved with the project and in patches.

## Settings

The project saves every setting below. Click **Analyse again with the current settings** to apply analysis changes to the loaded recordings. Live input and playback settings take effect immediately and support host automation.

| Setting | What it does |
|---|---|
| **Analysis** | |
| Slicing mode | **Onset** cuts at the start of each sound. **Granular** cuts grains of a fixed length at a fixed spacing, for sustained material. |
| Onset threshold, Onset metric | How large a change starts a new slice, and which kind of change is measured. |
| Shortest slice (hops) | The minimum slice length, in steps of about 12 ms. |
| Grain size | In Granular mode, how long each grain is (5 to 2000 ms, 60 ms by default). |
| Grain hop | In Granular mode, how far apart grains start (5 to 2000 ms, 30 ms by default). |
| MFCC coefficients | How much detail the timbre measurement keeps. |
| Map neighbours, Map minimum distance | More neighbours give the layout a wider view of the collection. A smaller minimum distance lets similar sounds cluster more tightly. |
| **Live input** | |
| Match live input | Turns matching on or off. |
| Input gate | Input below this level, in dB, plays nothing. |
| Pitch weight | At 0, only timbre matters. At 1, pitch decides between sounds with reliable pitch estimates. If either pitch is uncertain, Kit-Cat compares timbre. |
| Variation (Top-K) | How many of the closest slices to pick from at random. 1 always plays the closest. |
| Repetition penalty | How strongly to avoid slices from the last few grains. |
| **Playback** | |
| Crossfade | The fade between dots when playing the map with the mouse, and the fade in and out of a slice played from a key. |
| Slice length | How long each slice plays, counted from where it starts. 0 plays each slice to its own end. A longer time runs on into the rest of the file and stops at the end of the file. It applies to the map, to keys and to live input, where it sets the length of each grain. |

The settings button at the top right holds the theme colour and interface zoom, saved on this computer rather than in the project.

## Patches

A patch saves the slice boundaries and map, MIDI assignments, control values and colour presets. Keep the original audio files. Kit-Cat reads the samples from those files when you reopen the patch. The patch controls are in the top bar.

- The name is the patch's file name. Click it to rename the patch and its file.
- The save button saves the patch to its file. It is lit only while there are unsaved changes.
- The patch menu lists recent files and lets you open a file or save a copy. Choose **new patch** to return to the defaults with no recordings or assignments.

New patches are saved in `~/Music/Kit-Cat/Patches`, with the `.kitcat` extension, as Untitled, Untitled (2) and so on. Opening another patch or starting a new one with unsaved changes asks first whether to save them, discard them or save them as another file. Dismissing the dialog keeps the current patch open.

If Kit-Cat cannot reuse the saved analysis, it tries to analyse the recordings again at the saved location. Check the status line before playing. After a fresh analysis, an assigned key can point to a different slice. A host project saves the same state and remembers the patch name.
