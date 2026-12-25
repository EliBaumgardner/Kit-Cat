# Kit-Cat modules

To change how Kit-Cat cuts recordings, start in **Analysis**. To change which slice answers a sound, start in **Processor**. To change what a click on the map means, start in **Editor**. **Plugin** creates the window for the host.

[Architecture](Architecture.md) follows one recording from analysis to playback. This page shows which modules can use each other's declarations.

| Module | Folder | Imports |
|---|---|---|
| [`KitCat.Analysis`](#kitcatanalysis) | `Source/Processor/Corpus/Analysis` | no other module of the project |
| [`KitCat.Processor`](#kitcatprocessor) | `Source/Processor` | `KitCat.Analysis`, `JuceKit.Core` |
| [`KitCat.Editor`](#kitcateditor) | `Source/Editor` | `KitCat.Processor`, `KitCat.Analysis`, `JuceKit.Core` |
| [`KitCat.Plugin`](#kitcatplugin) | `Source/Plugin` | the editor and the processor |
| [`KitCat.TestSupport`](#kitcattestsupport) | `Tests/Support` | the processor, the analysis, `JuceKit.Core` |
| [`JuceKit.Core`](#jucekitcore) | JuceKit's `Core` | none |

Imports go one way. The processor never imports the editor, and the analysis imports neither. A library links only the modules below it, so the compiler refuses an import in the other direction.

## KitCat.Analysis

The analysis module turns recordings into playable slices. It produces both the map positions a musician can browse and the search index the processor needs for live matching. It can also reopen a saved analysis without choosing new slice boundaries.

The plugin runs analysis on a worker thread. The module has no dependency on playback or the editor, so the command-line program `KitCatProbe` can run the same analysis on its own.

## KitCat.Processor

`KitCatAudioProcessor` owns the state and sound of a plugin instance even when its window is closed. It coordinates four areas.

- **`Corpus/`** loads a corpus in the background and publishes it to the audio thread. The `Analysis/` folder inside it is the module `KitCat.Analysis`.
- **`Document/`** is the saved state: the settings and the key mappings.
- **`Playback/`** runs on the audio thread. It measures live input, matches it to slices and plays them.
- **`Channels/`** carries what the audio thread reports to the window.

## KitCat.Editor

The editor turns gestures into playback requests and document edits. `MappingSession` remembers a partially completed key assignment while the window is open. The processor keeps the completed assignment so a MIDI keyboard can play it after the window closes.

## KitCat.Plugin

Joins the processor and the window. `KitCatPlugin` derives from `KitCatAudioProcessor` and creates the editor, which the processor itself knows nothing about. JUCE's plugin wrappers create it by calling `createPluginFilter`.

## KitCat.TestSupport

Setup that more than one test file uses: audio files and signals (`TestAudioFiles`), made-up corpora (`TestCorpus`), and host parameter changes expressed in control units (`TestProcessor`).

## JuceKit.Core

The parts Kit-Cat shares with SequenceTree, from the [JuceKit](https://github.com/EliBaumgardner/JuceKit) submodule. Its namespace `KitUI` holds window components, and its namespace `JuceKit` holds what a processor uses, such as patch files, background jobs and the queues between threads. The processor can use `JuceKit::InterfaceIdentifiers` to save palette entries without importing the controls that edit them.

## How a module is put together

[JuceKit.json](../JuceKit.json) lists each module with its folder and what it links. Each class is a part of its module, named in the first line of its `.cppm` file: `export module KitCat.Processor:SlicePlayer;`.

No file declares the module as a whole. The build finds the parts and writes that file itself, for example `cmake-build-debug/JuceKit/KitCatProcessor/KitCat.Processor.cppm`. A new class therefore needs no list to be updated.

When a module is added, or what one is for changes, update this page.
