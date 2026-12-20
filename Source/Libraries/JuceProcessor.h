#pragma once

import std;

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>

#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>

#if JUCE_IOS || JUCE_LINUX || JUCE_BSD
#include <signal.h>
#endif

/*
    JuceProcessor is what the analysis and the processor may use from Kit-Cat's libraries: the
    JUCE modules they build on (core, events, data structures, graphics, the audio modules and
    audio formats, which reads the corpus files) and the ArsNovaUI identifier header the saved
    state reads. The build compiles it once as a header unit, and a file takes it with
    `import "Libraries/JuceProcessor.h";`. Unlike a named module, the import carries JUCE's macros
    (jassert, JUCE_WINDOWS) and its internal constants (juce::Colours), so no file includes a JUCE
    header of its own. The header imports std before JUCE, so the standard-library classes JUCE's
    headers reach are the ones `import std;` gives every other file, not a second copy only this
    header unit holds.

    On Linux a failed jassert stops the program in the debugger by calling ::kill with SIGTRAP,
    which <signal.h> declares, so it is included on the platforms where jassert expands to that
    call.
*/
