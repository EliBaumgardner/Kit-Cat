# Fails when a source folder includes one ranked at or above it, or when a folder under Source is
# missing from the ranks.
#
# The ranks follow the two roots and the processor's layers, highest first:
#   Editor                     the editor and everything it shows; builds on the processor
#   Probe                      the KitCatProbe command line; runs the analysis alone
#   Processor                  the processor root, which owns every layer below
#   Processor/Corpus           builds a corpus off the audio thread and publishes it to it
#   Processor/Document         the saved state: parameters, identifiers, note mappings
#   Processor/Playback         the audio thread: live input, analysis, matching, slice playback
#   Processor/Channels         the lock-free channels from the audio thread to the editor
#   Processor/Corpus/Analysis  slicing, descriptors, the map layout and the matching index
#
# A file may include its own folder or any folder ranked below it, never one at or above it,
# so no chain of includes between folders can come back to where it started.
#
# Run as: cmake -DSOURCE_DIR=<repo>/Source -P CheckLayering.cmake

set(ranks
    Editor
    Probe
    Processor
    Processor/Corpus
    Processor/Document
    Processor/Playback
    Processor/Channels
    Processor/Corpus/Analysis
)

set(violations "")

file(GLOB_RECURSE entries LIST_DIRECTORIES true RELATIVE "${SOURCE_DIR}" "${SOURCE_DIR}/*")

foreach(entry IN LISTS entries)
    if(IS_DIRECTORY "${SOURCE_DIR}/${entry}" AND NOT entry IN_LIST ranks)
        list(APPEND violations "Source/${entry} is not in the ranks")
    endif()
endforeach()

foreach(folder IN LISTS ranks)
    list(FIND ranks "${folder}" folderRank)

    file(GLOB sources "${SOURCE_DIR}/${folder}/*.h" "${SOURCE_DIR}/${folder}/*.cpp")

    foreach(source IN LISTS sources)
        file(STRINGS "${source}" includes REGEX "^#include \"[A-Za-z/]+/[A-Za-z]+\\.h\"")

        foreach(line IN LISTS includes)
            string(REGEX REPLACE "^#include \"([A-Za-z/]+)/[A-Za-z]+\\.h\".*$" "\\1" included "${line}")

            list(FIND ranks "${included}" includedRank)

            if(NOT included STREQUAL folder AND NOT includedRank GREATER folderRank)
                list(APPEND violations "${source}: ${line}")
            endif()
        endforeach()
    endforeach()
endforeach()

if(violations)
    list(JOIN violations "\n" message)
    message(FATAL_ERROR "The source folders break their layering:\n${message}")
endif()

message(STATUS "Layering holds")
