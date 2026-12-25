cmake_minimum_required(VERSION 3.28)

set(JUCEKIT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/External/JuceKit" CACHE PATH "Checkout of JuceKit, whose Tools folder holds the build functions and toolchain this project uses and whose Core folder holds the module JuceKit.Core")

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${JUCEKIT_PATH}/Tools/Toolchain.cmake)
endif()

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(KitCat VERSION 0.0.1)

option(KITCAT_REALTIME_SANITIZER "Build everything with -fsanitize=realtime and add KitCat_RealtimeTests; needs upstream clang 20 or later" OFF)
option(KITCAT_ADDRESS_SANITIZER "Build everything with -fsanitize=address,undefined" OFF)
option(KITCAT_WARNINGS_AS_ERRORS "Treat warnings in Kit-Cat's own sources as errors" OFF)
option(KITCAT_FUNCTION_EFFECTS "Warn when processBlock calls a function not marked [[clang::nonblocking]]" OFF)

# The debug build installs the AU and VST3 over the system copies so a host picks up each build
# without a manual copy. Only cmake-build-debug and cmake-build-release exist for this reason: a
# third tree would leave the installed plugins from different builds. Sanitizer builds never
# install, because a sanitized plugin cannot load in a host built without the sanitizer runtime.
set(KITCAT_COPY_PLUGIN TRUE)

if(KITCAT_REALTIME_SANITIZER)
    add_compile_options(-fsanitize=realtime)
    add_link_options(-fsanitize=realtime)
    set(KITCAT_COPY_PLUGIN FALSE)
endif()

if(KITCAT_ADDRESS_SANITIZER)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
    set(KITCAT_COPY_PLUGIN FALSE)
endif()

# Checks [[clang::nonblocking]] at compile time: processBlock calling a function not known to be
# nonblocking is warned about. JUCE marks none of its functions, so every JUCE call warns, and the
# check is a list to read through rather than a gate; the RealtimeSanitizer test is the gate.
if(KITCAT_FUNCTION_EFFECTS)
    set(KITCAT_OPTIONS -Wfunction-effects -Wno-error=function-effects)
else()
    set(KITCAT_OPTIONS -Wno-function-effects)
endif()

if(KITCAT_WARNINGS_AS_ERRORS)
    list(APPEND KITCAT_OPTIONS -Werror)
endif()

# Only Kit-Cat's own targets are scanned for module imports; JUCE, FluCoMa and Catch2 are plain
# headers and sources.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_subdirectory(External/JUCE)
add_subdirectory(External/flucoma-core)

include(${JUCEKIT_PATH}/Tools/JuceKit.cmake)

jucekit_plugin(KitCat
        PRODUCT_NAME "Kit-Cat"
        COMPANY_NAME "ArsNova"
        COPY_PLUGIN_AFTER_BUILD ${KITCAT_COPY_PLUGIN}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        FORMATS AU VST3 Standalone
        PLUGIN_MANUFACTURER_CODE Arnv
        PLUGIN_CODE Kcat
)

# Each layer is one C++20 named module and one static library: KitCat.Analysis (KitCatAnalysis),
# KitCat.Processor (KitCatProcessor), KitCat.Editor (KitCatEditor) and KitCat.Plugin
# (KitCatPlugin). JuceKit.json lists them, with the folder each is in and the libraries each links,
# and jucekit_project declares them. JuceKit finds a module's files by their module line: its .cppm files are
# its interface and its .cpp files are implementation units. It writes the module's primary
# interface, which exports every interface partition, into the build folder.
# A library can import only the modules it links, and it links only the layers below it, so the
# compiler refuses an import against the direction. Source/ is on the include path for the header
# units. JuceKit turns on module scanning for every file that uses modules and has Clang write each
# interface's compiled form reduced to what importers can reach (-fmodules-reduced-bmi).
#
# JuceKit.Core is JuceKit's own module: KitUI, the patch files and the rest of what this plugin and
# SequenceTree share. JuceKit.json lists it without a folder, so jucekit_project builds it from
# JuceKit's, as the library JuceKitCore, with this project's settings.
#
# JUCE is compiled once, into the plugin target, as JUCE requires. The module libraries, and the
# header units they import, take JUCE's headers from JuceKitCoreHeaders, which carries no source, and
# compile with the plugin target's definitions, so every file sees the same JucePlugin_ settings as
# the JUCE code it links against. KitCatPluginDefinitions, which jucekit_plugin makes, gives a module
# those definitions through privateUses in JuceKit.json.
#
# A file takes JUCE by importing one of JuceKit's header units: "JuceKit/JuceProcessor.h" is what the
# analysis and the processor may use, and "JuceKit/JuceInterface.h" adds JUCE's interface modules.
# The layer check holds a file to the library headers the headers it imports reach, so a processor
# file that imports JuceInterface fails SourceLayers. Libraries/FluCoMa.h is FluCoMa and the Eigen
# headers it is built on, for the analysis, TargetAnalyser and their tests; it imports JuceProcessor
# before its includes, so the system headers both libraries reach are declared once, in JUCE's unit.
function(kitcat_module target)
    jucekit_plugin_module(${target})
    if(NOT target STREQUAL "JuceKitCore")
        target_compile_options(${target} PRIVATE ${KITCAT_OPTIONS})
    endif()
endfunction()

# The modules JuceKit.json lists, each built with kitcat_module's settings, and std, the C++
# standard library's own module, which every unit takes with `import std;` instead of including the
# standard headers. jucekit_project builds std as KitCatStandard from the source the C++ library
# ships, named by CMAKE_CXX_STDLIB_MODULES_JSON, which JuceKit's Toolchain.cmake sets on macOS and
# Linux. The header units import it too, so the standard declarations their JUCE headers reach are
# the module's.
#
#   KitCat.Analysis: slicing, descriptors, the map layout and the matching index.
#   KitCat.Processor: the plugin instance without its editor, over its Corpus, Document, Playback
#   and Channels layers.
#   KitCat.Editor: the plugin's window, the mapping rules and the views.
#   KitCat.Plugin: KitCatPlugin, the processor with its editor, and createPluginFilter, which
#   JUCE's plugin wrappers call.
#   KitCat.TestSupport: the setup more than one test file uses.
jucekit_project(SETUP kitcat_module)

set(kitcat_juce_modules juce::juce_audio_utils juce::juce_audio_formats juce::juce_gui_extra)

jucekit_link_plugin(KitCat MODULES KitCatPlugin KitCatEditor KitCatProcessor KitCatAnalysis JuceKitCore JUCE ${kitcat_juce_modules})

# KitCatProbe runs the analysis alone. It links KitCat.Analysis and compiles JUCE itself, with
# the plugin target's definitions so it sees JUCE as the module libraries do. Kit-Cat's own options
# go on its one file, not on the JUCE sources compiled into it.
add_executable(KitCatProbe Source/Probe/ProbeMain.cpp)
target_compile_features(KitCatProbe PRIVATE cxx_std_23)
set_source_files_properties(Source/Probe/ProbeMain.cpp PROPERTIES COMPILE_OPTIONS "${JUCEKIT_WARNINGS};${KITCAT_OPTIONS}")

set_target_properties(KitCatProbe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/KitCatProbe_artefacts/$<CONFIG>)
target_link_libraries(KitCatProbe PRIVATE KitCatAnalysis KitCatPluginDefinitions ${kitcat_juce_modules} juce::juce_recommended_config_flags)

jucekit_catch(${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2)

jucekit_checks(ROOT ${CMAKE_CURRENT_SOURCE_DIR} HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/Tests)

# The tests are every file under Tests/Unit and Tests/Integration, so a new test file is compiled by
# the next build. RealtimeTests.cpp belongs to KitCat_RealtimeTests alone.
set(realtime_tests ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/RealtimeTests.cpp)
file(GLOB_RECURSE kitcat_test_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Unit/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/*.cpp)
list(REMOVE_ITEM kitcat_test_sources ${realtime_tests})

jucekit_test(KitCat_Tests
        SOURCES ${kitcat_test_sources}
        LIBRARIES KitCatProgram KitCatTestSupport KitCatPluginDefinitions
        OPTIONS ${KITCAT_OPTIONS}
)

if(KITCAT_REALTIME_SANITIZER)
    jucekit_test(KitCat_RealtimeTests
            SOURCES ${realtime_tests}
            LIBRARIES KitCatProgram KitCatTestSupport KitCatPluginDefinitions
            OPTIONS ${KITCAT_OPTIONS}
    )
endif()
