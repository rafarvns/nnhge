# The engine's version, read from its one place: engine/core/include/nnh/version.hpp (spec 034 FR-1, D57). The header
# holds five lines in a fixed shape, each exactly once at the start of a line:
#   #define NNH_VERSION_MAJOR 1
#   #define NNH_VERSION_MINOR 0
#   #define NNH_VERSION_PATCH 0
#   #define NNH_VERSION_LABEL "rc.1"        "" for a release, "rc.N" (N 1..999) for a candidate, "dev" between releases
#   #define NNH_VERSION_STRING "1.0.0-rc.1"  MAJOR.MINOR.PATCH, then -LABEL when there is one
# Numbers have no leading zeros and stay below 1000 (NNH_VERSION = major * 1000000 + minor * 1000 + patch fits an int).
# Used by the top-level CMakeLists.txt before project(), and by `cmake -P` scripts (scripts/release/). Tested by the
# ctest version_read (tests/version/read_check.cmake).
#
#   nnh_version_parse(<header> <prefix> <error_var>)  sets <prefix>_MAJOR/_MINOR/_PATCH/_LABEL/_STRING, or <error_var>
#   nnh_version_read(<header> <prefix>)               the same; a bad header stops with FATAL_ERROR naming the line
#   nnh_version_parse_text(<text> <where> <prefix> <error_var>)  the header's text (`git show <ref>:<header>`); errors
#                                                     name `where`
include_guard(GLOBAL)

function(nnh_version_parse header prefix error_var)
    if(NOT EXISTS "${header}")
        set(${error_var} "${header}: no such file" PARENT_SCOPE)
        return()
    endif()
    file(READ "${header}" text)
    nnh_version_parse_text("${text}" "${header}" P err)
    set(${error_var} "${err}" PARENT_SCOPE)
    foreach(part MAJOR MINOR PATCH LABEL STRING)
        if(DEFINED P_${part})
            set(${prefix}_${part} "${P_${part}}" PARENT_SCOPE)
        endif()
    endforeach()
endfunction()

function(nnh_version_parse_text text header prefix error_var)
    set(${error_var} "" PARENT_SCOPE)
    # A CMake list of the lines: '\r' dropped (a CRLF checkout), list characters neutralised (no valid line holds them).
    string(REPLACE "\r" "" text "${text}")
    string(REGEX REPLACE "[];[\\]" "_" text "${text}")
    string(REPLACE "\n" ";" lines "${text}")
    set(names MAJOR MINOR PATCH LABEL STRING)
    set(number 0)
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        if(NOT line MATCHES "^#define[ \t]+NNH_VERSION_(MAJOR|MINOR|PATCH|LABEL|STRING)[ \t]+(.*)$")
            continue()
        endif()
        set(name "${CMAKE_MATCH_1}")
        string(REGEX REPLACE "[ \t]*//.*$" "" value "${CMAKE_MATCH_2}")
        string(STRIP "${value}" value)
        if(DEFINED line_${name})
            set(${error_var} "${header}:${number}: NNH_VERSION_${name} defined twice (first at line ${line_${name}})"
                PARENT_SCOPE)
            return()
        endif()
        set(line_${name} ${number})
        set(value_${name} "${value}")
    endforeach()
    foreach(name IN LISTS names)
        if(NOT DEFINED line_${name})
            set(${error_var} "${header}: no #define NNH_VERSION_${name} line" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    foreach(name MAJOR MINOR PATCH)
        set(v "${value_${name}}")
        set(where "${header}:${line_${name}}: NNH_VERSION_${name} ${v}")
        if(NOT v MATCHES "^[0-9]+$")
            set(${error_var} "${where} is not a number" PARENT_SCOPE)
            return()
        elseif(NOT v MATCHES "^(0|[1-9][0-9]*)$")
            set(${error_var} "${where} is not a number without leading zeros" PARENT_SCOPE)
            return()
        elseif(v GREATER_EQUAL 1000)
            set(${error_var} "${where} is 1000 or more" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(label_text "${value_LABEL}")
    if(NOT label_text MATCHES "^\"(|dev|rc\\.[1-9][0-9]?[0-9]?)\"$") # rc.1 .. rc.999, like the numbers
        set(${error_var} "${header}:${line_LABEL}: NNH_VERSION_LABEL ${label_text} is not \"\", \"dev\" or \"rc.N\" (N 1..999)"
            PARENT_SCOPE)
        return()
    endif()
    set(label "${CMAKE_MATCH_1}")
    set(expected "${value_MAJOR}.${value_MINOR}.${value_PATCH}")
    if(NOT label STREQUAL "")
        string(APPEND expected "-${label}")
    endif()
    if(NOT value_STRING STREQUAL "\"${expected}\"")
        set(${error_var} "${header}:${line_STRING}: NNH_VERSION_STRING ${value_STRING} is not \"${expected}\" (the parts above)"
            PARENT_SCOPE)
        return()
    endif()
    set(${prefix}_MAJOR "${value_MAJOR}" PARENT_SCOPE)
    set(${prefix}_MINOR "${value_MINOR}" PARENT_SCOPE)
    set(${prefix}_PATCH "${value_PATCH}" PARENT_SCOPE)
    set(${prefix}_LABEL "${label}" PARENT_SCOPE)
    set(${prefix}_STRING "${expected}" PARENT_SCOPE)
endfunction()

macro(nnh_version_read header prefix)
    nnh_version_parse("${header}" ${prefix} _nnh_version_error)
    if(NOT _nnh_version_error STREQUAL "")
        message(FATAL_ERROR "NNHGE version: ${_nnh_version_error}")
    endif()
endmacro()
