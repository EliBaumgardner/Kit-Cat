# Modules

Kit-Cat is built from C++23 named modules. A module is a folder of classes that is compiled into its own static library. Other code uses it with one line, such as `import KitCat.Processor;`, and sees only what the module marks `export`.

This page says what each module is for. [Architecture](Architecture.md) follows the audio, the corpus and an edit through them.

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

Turns audio files into a corpus. `SliceAnalysis` cuts each file into slices and describes each slice with FluCoMa. `MapLayout` lays the slices out on a 2D map, and `CorpusIndex` builds the index that live matching searches. `CorpusAnalysis` runs the whole analysis, and saves and loads it.

The analysis runs on a worker thread, never on the audio thread. It imports no other Kit-Cat module, so the command-line program `KitCatProbe` can run it on its own.

## KitCat.Processor

The plugin instance without its window. `KitCatAudioProcessor`, in `PluginProcessor.cppm`, is what the host creates. Below it are four layers, each a folder:

- **`Corpus/`** loads a corpus in the background and publishes it to the audio thread. The `Analysis/` folder inside it is the module `KitCat.Analysis`.
- **`Document/`** is the saved state: the settings and the key mappings.
- **`Playback/`** runs on the audio thread. It measures live input, matches it to slices and plays them.
- **`Channels/`** carries what the audio thread reports to the window.

## KitCat.Editor

The plugin's window. `KitCatAudioProcessorEditor`, in `PluginEditor.cppm`, holds the four views: `CorpusBar`, `ParameterPanel` with its `SectionBar`, `CorpusMap` and `KeyboardBar`. `MappingSession` holds the rules for mapping keys to slices. Only the plugin module and the tests import it.

## KitCat.Plugin

Joins the processor and the window. `KitCatPlugin` derives from `KitCatAudioProcessor` and creates the editor, which the processor itself knows nothing about. JUCE's plugin wrappers create it by calling `createPluginFilter`.

## KitCat.TestSupport

Setup that more than one test file uses: audio files and signals (`TestAudioFiles`), made-up corpora (`TestCorpus`), and a processor driven as a host drives it (`TestProcessor`).

## JuceKit.Core

The parts Kit-Cat shares with SequenceTree, from the [JuceKit](https://github.com/EliBaumgardner/JuceKit) submodule. Its namespace `KitUI` holds window components, and its namespace `JuceKit` holds what a processor uses, such as patch files, background jobs and the queues between threads. The processor may use no `KitUI` name; the keys its settings are saved under are `JuceKit::InterfaceIdentifiers`.

## How a module is put together

[JuceKit.json](../JuceKit.json) lists each module with its folder and what it links. Each class is a part of its module, named in the first line of its `.cppm` file: `export module KitCat.Processor:SlicePlayer;`.

No file declares the module as a whole. The build finds the parts and writes that file itself, for example `cmake-build-debug/JuceKit/KitCatProcessor/KitCat.Processor.cppm`. A new class therefore needs no list to be updated.

When a module is added, or what one is for changes, update this page.
