cmake_minimum_required(VERSION 3.28)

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
    add_compile_options(-fsanitize=realtime -fdelayed-template-parsing -Wno-delayed-template-parsing-in-cxx20)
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

target_compile_features(KitCat PRIVATE cxx_std_20)

target_compile_options(KitCat PRIVATE ${KITCAT_WARNINGS})

target_compile_definitions(KitCat PRIVATE
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_compile_definitions(KitCat PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_sources(KitCat PRIVATE
        Source/Processor/Corpus/Analysis/SliceAnalysis.cpp
        Source/Processor/Corpus/Analysis/FrameAnalyser.cpp
        Source/Processor/Corpus/Analysis/LowPassFilter.cpp
        Source/Processor/Corpus/Analysis/CorpusAnalysis.cpp
        Source/Processor/Corpus/Analysis/CorpusIndex.cpp
        Source/Processor/Corpus/Analysis/MapLayout.cpp
        Source/Processor/Corpus/CorpusPublisher.cpp
        Source/Processor/Corpus/CorpusLoader.cpp
        Source/Processor/Document/StateIdentifiers.cpp
        Source/Processor/Document/Parameters.cpp
        Source/Processor/Document/NoteMappings.cpp
        Source/Processor/Playback/LiveInput.cpp
        Source/Processor/Playback/SlicePlayer.cpp
        Source/Processor/Playback/TargetAnalyser.cpp
        Source/Processor/Playback/TargetMatcher.cpp
        Source/Processor/PluginProcessor.cpp
        Source/Editor/CorpusMap.cpp
        Source/Editor/CorpusBar.cpp
        Source/Editor/KeyboardBar.cpp
        Source/Editor/ParameterPanel.cpp
        Source/Editor/MappingSession.cpp
        Source/Editor/PluginEditor.cpp
)

target_include_directories(KitCat PRIVATE Source)

target_link_libraries(KitCat
        PRIVATE
            FLUID_DECOMPOSITION
            ArsNovaUI
            juce::juce_audio_utils
            juce::juce_audio_formats
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
)

juce_add_console_app(KitCatProbe PRODUCT_NAME "KitCatProbe")

target_compile_features(KitCatProbe PRIVATE cxx_std_20)

target_compile_definitions(KitCatProbe PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_compile_options(KitCatProbe PRIVATE ${KITCAT_WARNINGS})

target_sources(KitCatProbe PRIVATE
        Source/Probe/ProbeMain.cpp
        Source/Processor/Corpus/Analysis/SliceAnalysis.cpp
        Source/Processor/Corpus/Analysis/FrameAnalyser.cpp
        Source/Processor/Corpus/Analysis/LowPassFilter.cpp
        Source/Processor/Corpus/Analysis/CorpusAnalysis.cpp
        Source/Processor/Corpus/Analysis/CorpusIndex.cpp
        Source/Processor/Corpus/Analysis/MapLayout.cpp
)

# -Werror goes on Kit-Cat's own files only. The ArsNovaUI and JUCE sources compiled into the same
# targets still show their warnings, but a deprecation in either cannot fail the build.
if(KITCAT_WARNINGS_AS_ERRORS)
    get_target_property(KITCAT_PLUGIN_SOURCES KitCat SOURCES)
    get_target_property(KITCAT_PROBE_SOURCES KitCatProbe SOURCES)
    set(KITCAT_OWN_SOURCES ${KITCAT_PLUGIN_SOURCES} ${KITCAT_PROBE_SOURCES})
    list(FILTER KITCAT_OWN_SOURCES INCLUDE REGEX "^Source/")
    list(REMOVE_DUPLICATES KITCAT_OWN_SOURCES)
    set_source_files_properties(${KITCAT_OWN_SOURCES} PROPERTIES COMPILE_OPTIONS -Werror)
endif()

target_include_directories(KitCatProbe PRIVATE Source)

target_link_libraries(KitCatProbe
        PRIVATE
            FLUID_DECOMPOSITION
            juce::juce_audio_formats
            juce::juce_graphics
        PUBLIC
            juce::juce_recommended_config_flags
)

add_subdirectory(External/Catch2)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2/extras)
include(Catch)
enable_testing()

add_executable(KitCat_Tests
        Tests/Support/JuceTestMain.cpp
        Tests/Support/TestCorpus.cpp
        Tests/Support/TestProcessor.cpp
        Tests/Support/TestAudioFiles.cpp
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
)

target_compile_features(KitCat_Tests PRIVATE cxx_std_20)

target_include_directories(KitCat_Tests PRIVATE Source Tests External/JUCE/modules ${ARSNOVAUI_PATH})

target_link_libraries(KitCat_Tests PRIVATE KitCat FLUID_DECOMPOSITION Catch2::Catch2)

catch_discover_tests(KitCat_Tests DISCOVERY_MODE PRE_TEST)

# Kit-Cat is one target rather than a static library per folder: the analysis code includes
# FluCoMa headers that define functions outside a class, and a second library compiling them
# would break the one-definition rule. The layers are kept by this check instead.
add_test(NAME KitCat_Layering COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/Source -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckLayering.cmake)

if(KITCAT_REALTIME_SANITIZER)
    add_executable(KitCat_RealtimeTests
            Tests/Support/JuceTestMain.cpp
            Tests/Support/TestCorpus.cpp
            Tests/Support/TestProcessor.cpp
            Tests/Integration/RealtimeTests.cpp
    )

    target_compile_features(KitCat_RealtimeTests PRIVATE cxx_std_20)

    target_include_directories(KitCat_RealtimeTests PRIVATE Source Tests External/JUCE/modules ${ARSNOVAUI_PATH})

    target_link_libraries(KitCat_RealtimeTests PRIVATE KitCat FLUID_DECOMPOSITION Catch2::Catch2)

    catch_discover_tests(KitCat_RealtimeTests DISCOVERY_MODE PRE_TEST)
endif()
