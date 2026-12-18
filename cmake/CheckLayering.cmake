# Fails when a source folder includes one it may not, and proves the folders form no cycle.
#
# The folders, lowest first, and what each may include besides itself:
#   Analysis   nothing: FluCoMa and juce_core only
#   Audio      Analysis
#   State      Analysis, Audio (Parameters takes its ranges and defaults from them)
#   Processor  Analysis, Audio, State
#   Map        Analysis
#   UI         Analysis, State (ParameterPanel edits the parameters)
#   Editor     everything above
#   Probe      Analysis
#
# Every folder may include only folders earlier in this order, which the first loop checks, so
# no chain of includes between folders can come back to where it started. A folder under Source
# that is not in the order fails the check, so a new one cannot slip past it.
#
# Run as: cmake -DSOURCE_DIR=<repo>/Source -P CheckLayering.cmake

set(order Analysis Audio State Processor Map UI Editor Probe)

set(allowed_Analysis "")
set(allowed_Audio Analysis)
set(allowed_State Analysis Audio)
set(allowed_Processor Analysis Audio State)
set(allowed_Map Analysis)
set(allowed_UI Analysis State)
set(allowed_Editor Analysis Audio State Processor Map UI)
set(allowed_Probe Analysis)

set(violations "")
set(earlier "")

foreach(folder IN LISTS order)
    foreach(dependency IN LISTS allowed_${folder})
        if(NOT dependency IN_LIST earlier)
            list(APPEND violations "${folder} is allowed ${dependency}, which is not below it")
        endif()
    endforeach()

    list(APPEND earlier ${folder})
endforeach()

file(GLOB folders LIST_DIRECTORIES true RELATIVE "${SOURCE_DIR}" "${SOURCE_DIR}/*")

foreach(folder IN LISTS folders)
    if(IS_DIRECTORY "${SOURCE_DIR}/${folder}" AND NOT folder IN_LIST order)
        list(APPEND violations "Source/${folder} is not in the layering order")
    endif()
endforeach()

foreach(folder IN LISTS order)
    file(GLOB sources "${SOURCE_DIR}/${folder}/*.h" "${SOURCE_DIR}/${folder}/*.cpp")

    foreach(source IN LISTS sources)
        file(STRINGS "${source}" includes REGEX "^#include \"[A-Za-z]+/")

        foreach(line IN LISTS includes)
            string(REGEX REPLACE "^#include \"([A-Za-z]+)/.*$" "\\1" included "${line}")

            if(NOT included STREQUAL folder AND NOT included IN_LIST allowed_${folder})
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
