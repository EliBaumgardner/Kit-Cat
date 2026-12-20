cmake_minimum_required(VERSION 3.28)

set(ARSNOVA_PATH "${CMAKE_CURRENT_SOURCE_DIR}/External/ArsNova" CACHE PATH "Checkout of the ArsNova library, whose CMake folder holds the build functions and toolchain this project uses")

if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${ARSNOVA_PATH}/CMake/LLVMToolchain.cmake)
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

add_subdirectory(${ARSNOVA_PATH} ${CMAKE_CURRENT_BINARY_DIR}/ArsNova)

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
# (KitCatPlugin). arsnova_module finds a module's files by their module line: its .cppm files are
# its interface and its .cpp files are implementation units, and the primary interface
# (<Module>.cppm) re-exports every interface partition through the generated partition :Exports.
# A library can import only the modules it links, and it links only the layers below it, so the
# compiler refuses an import against the direction. Source/ is on the include path for the header
# units. Clang writes each interface's compiled form (its BMI) reduced to what importers can reach
# (-fmodules-reduced-bmi).
#
# JUCE and ArsNovaUI are compiled once, into the plugin target, as JUCE requires. The module
# libraries and header units therefore take JUCE's and ArsNovaUI's headers from
# KitCatLibraryHeaders, which carries no source, and compile with the plugin target's definitions,
# so every file sees the same JucePlugin_ settings as the JUCE code it links against.
set(plugin_definitions $<TARGET_GENEX_EVAL:KitCat,$<TARGET_PROPERTY:KitCat,COMPILE_DEFINITIONS>>)

add_library(KitCatLibraryHeaders INTERFACE)
target_include_directories(KitCatLibraryHeaders INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/External/JUCE/modules $<TARGET_PROPERTY:ArsNovaUI,INTERFACE_INCLUDE_DIRECTORIES>)

function(kitcat_module target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/Source)
    set_target_properties(${target} PROPERTIES CXX_SCAN_FOR_MODULES ON POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_compile_options(${target} PRIVATE ${KITCAT_WARNINGS} $<$<CXX_COMPILER_ID:Clang>:-fmodules-reduced-bmi>)
    if(KITCAT_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
    target_link_libraries(${target} PRIVATE juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
endfunction()

function(kitcat_juce_module target)
    kitcat_module(${target})
    target_compile_definitions(${target} PRIVATE ${plugin_definitions})
endfunction()

# std: the C++ standard library's own module, which every unit takes with `import std;` instead of
# including the standard headers. arsnova_standard_library builds it from the source the C++
# library ships, named by CMAKE_CXX_STDLIB_MODULES_JSON, which ArsNova's LLVMToolchain.cmake sets
# on macOS. The header units import it too, so the standard declarations their JUCE headers reach
# are the module's.
arsnova_standard_library(KitCatStandard SETUP kitcat_module)

# JuceProcessor.h and JuceInterface.h in Source/Libraries are JUCE and ArsNovaUI as two header
# units, each compiled once and imported with `import "Libraries/JuceProcessor.h";`. An import
# carries the headers' macros and internal constants as well as their declarations, which a named
# module cannot. JuceProcessor holds what the analysis and the processor may use; JuceInterface
# imports it and adds JUCE's interface modules and ArsNovaUI. A target compiles its files with the
# units it is given, so a processor file that imports JuceInterface fails to find it.
arsnova_header_unit(KitCatProcessorUnit HEADER Source/Libraries/JuceProcessor.h LINK KitCatLibraryHeaders SETUP kitcat_juce_module)
arsnova_header_unit(KitCatInterfaceUnit HEADER Source/Libraries/JuceInterface.h IMPORTS KitCatProcessorUnit LINK KitCatLibraryHeaders SETUP kitcat_juce_module)

# FluCoMa.h is FluCoMa and the Eigen headers it is built on as a third header unit, for the analysis,
# TargetAnalyser and their tests. It imports JuceProcessor before its includes, so the system
# headers both libraries reach are declared once, in JUCE's unit.
arsnova_header_unit(KitCatFluCoMaUnit HEADER Source/Libraries/FluCoMa.h IMPORTS KitCatProcessorUnit LINK KitCatLibraryHeaders FLUID_DECOMPOSITION SETUP kitcat_juce_module)

# KitCat.Analysis: slicing, descriptors, the map layout and the matching index.
arsnova_module(KitCatAnalysis MODULE KitCat.Analysis DIRECTORY Source/Processor/Corpus/Analysis UNITS KitCatProcessorUnit KitCatFluCoMaUnit SETUP kitcat_juce_module)
target_link_libraries(KitCatAnalysis PUBLIC $<TARGET_NAME_IF_EXISTS:KitCatStandard> KitCatLibraryHeaders FLUID_DECOMPOSITION)

# KitCat.Processor: the plugin instance without its editor, over its Corpus, Document, Playback
# and Channels layers.
arsnova_module(KitCatProcessor MODULE KitCat.Processor DIRECTORY Source/Processor UNITS KitCatProcessorUnit KitCatFluCoMaUnit SETUP kitcat_juce_module)
target_link_libraries(KitCatProcessor PUBLIC KitCatAnalysis)

# KitCat.Editor: the plugin's window, the mapping rules and the views.
arsnova_module(KitCatEditor MODULE KitCat.Editor DIRECTORY Source/Editor UNITS KitCatInterfaceUnit SETUP kitcat_juce_module)
target_link_libraries(KitCatEditor PUBLIC KitCatProcessor)

# KitCat.Plugin: KitCatPlugin, the processor with its editor, and createPluginFilter, which JUCE's
# plugin wrappers call.
arsnova_module(KitCatPlugin MODULE KitCat.Plugin DIRECTORY Source/Plugin UNITS KitCatInterfaceUnit SETUP kitcat_juce_module)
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
# JUCE sources compiled into it, and so do the header units, through arsnova_use_units.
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
arsnova_use_units(KitCatProbe UNITS KitCatProcessorUnit SOURCES Source/Probe/ProbeMain.cpp)
set_target_properties(KitCatProbe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/KitCatProbe_artefacts/$<CONFIG>)
target_link_libraries(KitCatProbe PRIVATE KitCatAnalysis ${kitcat_juce_modules})

add_subdirectory(External/Catch2)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2/extras)
include(Catch)
enable_testing()

arsnova_checks(LAYERS ${CMAKE_CURRENT_SOURCE_DIR}/CMake/layers.json ROOT ${CMAKE_CURRENT_SOURCE_DIR} HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/Tests)

# KitCat.TestSupport: the setup more than one test file uses.
arsnova_module(KitCatTestSupport MODULE KitCat.TestSupport DIRECTORY Tests/Support UNITS KitCatProcessorUnit SETUP kitcat_juce_module)
target_link_libraries(KitCatTestSupport PUBLIC KitCatProcessor)

# The tests are every file under Tests/Unit and Tests/Integration, so a new test file is compiled by
# the next build. RealtimeTests.cpp belongs to KitCat_RealtimeTests alone.
set(test_main ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Support/JuceTestMain.cpp)
set(realtime_tests ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/RealtimeTests.cpp)
file(GLOB_RECURSE kitcat_test_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Unit/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Integration/*.cpp)
list(REMOVE_ITEM kitcat_test_sources ${realtime_tests})

add_executable(KitCat_Tests ${test_main} ${kitcat_test_sources})
kitcat_program(KitCat_Tests ${kitcat_test_sources})
target_link_libraries(KitCat_Tests PRIVATE KitCat KitCatTestSupport KitCatPlugin Catch2::Catch2)
arsnova_use_units(KitCat_Tests UNITS KitCatInterfaceUnit KitCatFluCoMaUnit SOURCES ${test_main} ${kitcat_test_sources})

catch_discover_tests(KitCat_Tests DISCOVERY_MODE PRE_TEST)

if(KITCAT_REALTIME_SANITIZER)
    add_executable(KitCat_RealtimeTests ${test_main} ${realtime_tests})
    kitcat_program(KitCat_RealtimeTests ${realtime_tests})
    target_link_libraries(KitCat_RealtimeTests PRIVATE KitCat KitCatTestSupport Catch2::Catch2)
    arsnova_use_units(KitCat_RealtimeTests UNITS KitCatInterfaceUnit SOURCES ${test_main} ${realtime_tests})

    catch_discover_tests(KitCat_RealtimeTests DISCOVERY_MODE PRE_TEST)
endif()
