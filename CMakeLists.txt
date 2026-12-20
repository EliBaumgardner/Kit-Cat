cmake_minimum_required(VERSION 3.28)

if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/cmake/LLVMToolchain.cmake)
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

set(KITCAT_WARNINGS -Wall -Wextra -Wno-unused-parameter)

# Checks [[clang::nonblocking]] at compile time: processBlock calling a function not known to be
# nonblocking is warned about. JUCE marks none of its functions, so every JUCE call warns, and the
# check is a list to read through rather than a gate; the RealtimeSanitizer test is the gate.
if(KITCAT_FUNCTION_EFFECTS)
    list(APPEND KITCAT_WARNINGS -Wfunction-effects -Wno-error=function-effects)
else()
    list(APPEND KITCAT_WARNINGS -Wno-function-effects)
endif()

# Only Kit-Cat's own targets are scanned for module imports; JUCE, FluCoMa, ArsNovaUI and Catch2
# are plain headers and sources.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_subdirectory(External/JUCE)
add_subdirectory(External/flucoma-core)

set(ARSNOVAUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/External/ArsNovaUI" CACHE PATH "Checkout of the ArsNovaUI library")
add_subdirectory(${ARSNOVAUI_PATH} ${CMAKE_CURRENT_BINARY_DIR}/ArsNovaUI)

juce_add_plugin(KitCat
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

target_compile_features(KitCat PRIVATE cxx_std_23)

target_compile_definitions(KitCat PRIVATE
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_compile_definitions(KitCat PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

# Each layer is one C++20 named module and one static library: KitCat.Analysis (KitCatAnalysis),
# KitCat.Processor (KitCatProcessor), KitCat.Editor (KitCatEditor) and KitCat.Plugin
# (KitCatPlugin). A module's .cppm files are its interface, listed in the library's CXX_MODULES
# file set, and the primary interface (<Module>.cppm) re-exports them; its .cpp files are
# implementation units. A library can import only the modules it links, and it links only the
# layers below it, so the compiler refuses an import against the direction. Source/ is on the
# include path for Libraries/JuceMacros.h, since macros never cross an import. Clang writes each
# interface's compiled form (its BMI) reduced to what importers can reach (-fmodules-reduced-bmi).
# CMake 4.5 and later compile `import std;` with these options and --precompile, a pairing Clang
# warns about (-Wreduced-bmi-output-overrided) although the BMI it writes is sound; the warning
# is off so a build with KITCAT_WARNINGS_AS_ERRORS can still build the std module.
#
# JUCE and ArsNovaUI are compiled once, into the plugin target, as JUCE requires. The module
# libraries therefore take JUCE's headers from KitCatJuceHeaders, which carries no JUCE source,
# and compile with the plugin target's definitions, so every file sees the same JucePlugin_
# settings as the JUCE code it links against.
set(plugin_definitions $<TARGET_GENEX_EVAL:KitCat,$<TARGET_PROPERTY:KitCat,COMPILE_DEFINITIONS>>)

add_library(KitCatJuceHeaders INTERFACE)
target_include_directories(KitCatJuceHeaders INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/External/JUCE/modules)

function(kitcat_module target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/Source)
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES ON POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_compile_options(${target} PRIVATE ${KITCAT_WARNINGS} $<$<CXX_COMPILER_ID:Clang>:-fmodules-reduced-bmi> $<$<CXX_COMPILER_ID:Clang>:-Wno-reduced-bmi-output-overrided>)
    if(KITCAT_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
    target_link_libraries(${target} PRIVATE juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
endfunction()

function(kitcat_juce_module target)
    kitcat_module(${target})
    target_compile_definitions(${target} PRIVATE ${plugin_definitions})
endfunction()

# `import std;` is built from the C++ library's own module source, which the toolchain file names
# in CMAKE_CXX_STDLIB_MODULES_JSON. CMake 4.5 and later build the module themselves for every
# target that scans for modules, and a second module named std beside theirs fails the build, so
# KitCatStandard is built only by older CMake. Every module library links it through
# KitCatLibraries.
if(CMAKE_VERSION VERSION_LESS 4.5)
    if(NOT EXISTS "${CMAKE_CXX_STDLIB_MODULES_JSON}")
        message(FATAL_ERROR "Set CMAKE_CXX_STDLIB_MODULES_JSON to the C++ library's libc++.modules.json; `import std;` is built from the source it names.")
    endif()

    cmake_path(GET CMAKE_CXX_STDLIB_MODULES_JSON PARENT_PATH standard_library_directory)
    file(READ "${CMAKE_CXX_STDLIB_MODULES_JSON}" standard_manifest)

    string(JSON standard_source  GET "${standard_manifest}" modules 0 source-path)
    string(JSON standard_include GET "${standard_manifest}" modules 0 local-arguments system-include-directories 0)

    cmake_path(ABSOLUTE_PATH standard_source  BASE_DIRECTORY "${standard_library_directory}" NORMALIZE)
    cmake_path(ABSOLUTE_PATH standard_include BASE_DIRECTORY "${standard_library_directory}" NORMALIZE)

    add_library(KitCatStandard STATIC)
    target_sources(KitCatStandard
            PUBLIC FILE_SET CXX_MODULES BASE_DIRS "${standard_include}" FILES
            "${standard_source}"
    )
    target_include_directories(KitCatStandard SYSTEM PRIVATE "${standard_include}")
    kitcat_module(KitCatStandard)
    target_compile_options(KitCatStandard PRIVATE -Wno-reserved-module-identifier)
endif()

# KitCat.Libraries and KitCat.Interface: JUCE and ArsNovaUI as two modules, written by
# cmake/GenerateLibraryModules.py. Each partition imports one of them instead of including the
# headers, so the headers are parsed once. Libraries holds what the analysis and the processor
# may use; Interface adds JUCE's interface modules and ArsNovaUI.
add_library(KitCatLibraries STATIC)
target_sources(KitCatLibraries
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Libraries FILES
        Source/Libraries/Libraries.cppm
)
kitcat_juce_module(KitCatLibraries)
target_include_directories(KitCatLibraries PUBLIC ${ARSNOVAUI_PATH})
target_link_libraries(KitCatLibraries PUBLIC $<TARGET_NAME_IF_EXISTS:KitCatStandard> KitCatJuceHeaders)

add_library(KitCatInterface STATIC)
target_sources(KitCatInterface
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Libraries/Interface FILES
        Source/Libraries/Interface/Interface.cppm
)
kitcat_juce_module(KitCatInterface)
target_include_directories(KitCatInterface PUBLIC $<TARGET_PROPERTY:ArsNovaUI,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(KitCatInterface PUBLIC KitCatLibraries)

# KitCat.Analysis: slicing, descriptors, the map layout and the matching index. FluCoMa's headers
# are included in the global module fragments of the units that use them.
add_library(KitCatAnalysis STATIC)
target_sources(KitCatAnalysis
        PRIVATE
        Source/Processor/Corpus/Analysis/CorpusAnalysis.cpp
        Source/Processor/Corpus/Analysis/CorpusIndex.cpp
        Source/Processor/Corpus/Analysis/FrameAnalyser.cpp
        Source/Processor/Corpus/Analysis/LowPassFilter.cpp
        Source/Processor/Corpus/Analysis/MapLayout.cpp
        Source/Processor/Corpus/Analysis/SliceAnalysis.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Processor/Corpus/Analysis FILES
        Source/Processor/Corpus/Analysis/Analysis.cppm
        Source/Processor/Corpus/Analysis/CorpusAnalysis.cppm
        Source/Processor/Corpus/Analysis/CorpusIndex.cppm
        Source/Processor/Corpus/Analysis/CorpusIndexSearch.cppm
        Source/Processor/Corpus/Analysis/FrameAnalyser.cppm
        Source/Processor/Corpus/Analysis/LowPassFilter.cppm
        Source/Processor/Corpus/Analysis/MapLayout.cppm
        Source/Processor/Corpus/Analysis/SliceAnalysis.cppm
)
kitcat_juce_module(KitCatAnalysis)
target_link_libraries(KitCatAnalysis PUBLIC KitCatLibraries FLUID_DECOMPOSITION)

# KitCat.Processor: the plugin instance without its editor, over its Corpus, Document, Playback
# and Channels layers.
add_library(KitCatProcessor STATIC)
target_sources(KitCatProcessor
        PRIVATE
        Source/Processor/Corpus/CorpusLoader.cpp
        Source/Processor/Corpus/CorpusPublisher.cpp
        Source/Processor/Document/NoteMappings.cpp
        Source/Processor/Document/Parameters.cpp
        Source/Processor/Document/PatchFiles.cpp
        Source/Processor/Document/RecentPatches.cpp
        Source/Processor/Document/StateIdentifiers.cpp
        Source/Processor/Document/UnsavedChanges.cpp
        Source/Processor/Playback/LiveInput.cpp
        Source/Processor/Playback/SlicePlayer.cpp
        Source/Processor/Playback/TargetAnalyser.cpp
        Source/Processor/Playback/TargetMatcher.cpp
        Source/Processor/PluginProcessor.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Processor FILES
        Source/Processor/Channels/AudioUIBridge.cppm
        Source/Processor/Channels/CommandFifo.cppm
        Source/Processor/Corpus/CorpusLoader.cppm
        Source/Processor/Corpus/CorpusPublisher.cppm
        Source/Processor/Document/NoteMappings.cppm
        Source/Processor/Document/Parameters.cppm
        Source/Processor/Document/PatchFiles.cppm
        Source/Processor/Document/RecentPatches.cppm
        Source/Processor/Document/StateIdentifiers.cppm
        Source/Processor/Document/UnsavedChanges.cppm
        Source/Processor/Playback/LiveInput.cppm
        Source/Processor/Playback/SlicePlayer.cppm
        Source/Processor/Playback/TargetAnalyser.cppm
        Source/Processor/Playback/TargetMatcher.cppm
        Source/Processor/PluginProcessor.cppm
        Source/Processor/Processor.cppm
)
kitcat_juce_module(KitCatProcessor)
target_link_libraries(KitCatProcessor PUBLIC KitCatAnalysis)

# KitCat.Editor: the plugin's window, the mapping rules and the views.
add_library(KitCatEditor STATIC)
target_sources(KitCatEditor
        PRIVATE
        Source/Editor/CorpusBar.cpp
        Source/Editor/CorpusMap.cpp
        Source/Editor/KeyboardBar.cpp
        Source/Editor/MappingSession.cpp
        Source/Editor/ParameterPanel.cpp
        Source/Editor/PatchControls.cpp
        Source/Editor/PluginEditor.cpp
        Source/Editor/SectionBar.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Editor FILES
        Source/Editor/CorpusBar.cppm
        Source/Editor/CorpusMap.cppm
        Source/Editor/Editor.cppm
        Source/Editor/KeyboardBar.cppm
        Source/Editor/MappingSession.cppm
        Source/Editor/ParameterPanel.cppm
        Source/Editor/PatchControls.cppm
        Source/Editor/PluginEditor.cppm
        Source/Editor/SectionBar.cppm
)
kitcat_juce_module(KitCatEditor)
target_link_libraries(KitCatEditor PUBLIC KitCatProcessor KitCatInterface)

# KitCat.Plugin: KitCatPlugin, the processor with its editor, and createPluginFilter, which JUCE's
# plugin wrappers call.
add_library(KitCatPlugin STATIC)
target_sources(KitCatPlugin
        PRIVATE
        Source/Plugin/KitCatPlugin.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Source/Plugin FILES
        Source/Plugin/KitCatPlugin.cppm
        Source/Plugin/Plugin.cppm
)
kitcat_juce_module(KitCatPlugin)
target_link_libraries(KitCatPlugin PUBLIC KitCatEditor)

target_link_libraries(KitCat
        PRIVATE
            ArsNovaUI
            juce::juce_audio_utils
            juce::juce_audio_formats
            KitCatPlugin
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
)

foreach(format IN ITEMS AU VST3 Standalone)
    if(TARGET KitCat_${format})
        target_compile_features(KitCat_${format} PRIVATE cxx_std_23)
    endif()
endforeach()

# The juce:: modules a program links when it compiles JUCE itself with the plugin target's
# definitions, as KitCatProbe and the tests do. Kit-Cat's warnings, and -Werror with
# KITCAT_WARNINGS_AS_ERRORS, go on the program's own files (kitcat_program's list), not on the
# JUCE sources compiled into it.
set(kitcat_juce_modules juce::juce_audio_utils juce::juce_audio_formats)

function(kitcat_program target)
    target_compile_features(${target} PRIVATE cxx_std_23)
    set(own_options ${KITCAT_WARNINGS})
    if(KITCAT_WARNINGS_AS_ERRORS)
        list(APPEND own_options -Werror)
    endif()
    set_source_files_properties(${ARGN} PROPERTIES COMPILE_OPTIONS "${own_options}")
    target_compile_definitions(${target} PRIVATE ${plugin_definitions})
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES ON POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(${target} PRIVATE juce::juce_recommended_config_flags)
endfunction()

# KitCatProbe runs the analysis alone. It links KitCat.Analysis and compiles JUCE itself, with
# the plugin target's definitions so it sees JUCE as the module libraries do.
add_executable(KitCatProbe Source/Probe/ProbeMain.cpp)
kitcat_program(KitCatProbe Source/Probe/ProbeMain.cpp)
set_target_properties(KitCatProbe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/KitCatProbe_artefacts/$<CONFIG>)
target_link_libraries(KitCatProbe PRIVATE KitCatAnalysis ${kitcat_juce_modules})

add_subdirectory(External/Catch2)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2/extras)
include(Catch)
enable_testing()

# KitCat.TestSupport: the setup more than one test file uses.
add_library(KitCatTestSupport STATIC)
target_sources(KitCatTestSupport
        PRIVATE
        Tests/Support/TestAudioFiles.cpp
        Tests/Support/TestCorpus.cpp
        Tests/Support/TestProcessor.cpp
        PUBLIC FILE_SET CXX_MODULES BASE_DIRS Tests/Support FILES
        Tests/Support/TestAudioFiles.cppm
        Tests/Support/TestCorpus.cppm
        Tests/Support/TestProcessor.cppm
        Tests/Support/TestSupport.cppm
)
kitcat_juce_module(KitCatTestSupport)
target_link_libraries(KitCatTestSupport PUBLIC KitCatProcessor)

set(kitcat_test_sources
        Tests/Unit/MatchingTests.cpp
        Tests/Unit/TargetAnalyserTests.cpp
        Tests/Unit/BridgeTests.cpp
        Tests/Unit/MapLayoutTests.cpp
        Tests/Unit/MidiMappingTests.cpp
        Tests/Unit/PlaybackTests.cpp
        Tests/Unit/MappingSessionTests.cpp
        Tests/Unit/SliceAnalysisTests.cpp
        Tests/Unit/CorpusMapTests.cpp
        Tests/Integration/LiveMatchingTests.cpp
        Tests/Integration/CorpusFileTests.cpp
        Tests/Integration/CorpusLoaderTests.cpp
        Tests/Integration/StateTests.cpp
        Tests/Integration/EditorWiringTests.cpp
        Tests/Integration/PatchTests.cpp
)
add_executable(KitCat_Tests Tests/Support/JuceTestMain.cpp ${kitcat_test_sources})
kitcat_program(KitCat_Tests ${kitcat_test_sources})
target_link_libraries(KitCat_Tests PRIVATE KitCat KitCatTestSupport KitCatPlugin Catch2::Catch2)

catch_discover_tests(KitCat_Tests DISCOVERY_MODE PRE_TEST)

# The folders keep their ranks in cmake/layers.json: a folder may import or include only folders
# ranked below it, and the processor's folders may not include the interface libraries.
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
add_test(NAME KitCat_Layering COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckLayers.py" --check)

# Every header and module interface has one overview block and no other comment (documentation/HeaderOverviews.md).
add_test(NAME KitCat_HeaderOverviews COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckHeaderOverviews.py")
add_test(NAME KitCat_HeaderOverviewFixtures COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/TestHeaderOverviews.py")

if(KITCAT_REALTIME_SANITIZER)
    add_executable(KitCat_RealtimeTests
            Tests/Support/JuceTestMain.cpp
            Tests/Integration/RealtimeTests.cpp
    )
    kitcat_program(KitCat_RealtimeTests Tests/Integration/RealtimeTests.cpp)
    target_link_libraries(KitCat_RealtimeTests PRIVATE KitCat KitCatTestSupport Catch2::Catch2)

    catch_discover_tests(KitCat_RealtimeTests DISCOVERY_MODE PRE_TEST)
endif()
