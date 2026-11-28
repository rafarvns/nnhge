# Prints the engine's version (the string: 1.0.0-rc.1) on stdout, read by the engine's own parser (spec 034 FR-1).
#   cmake -DHEADER=<file> -P scripts/release/print_version.cmake
#   cmake -DREPO=<repository> -DREF=<commit or tag> -P scripts/release/print_version.cmake   (`git show`; writes nothing)
# A bad or missing header: the parser's message on stderr, exit 1.
cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/nnh_version_read.cmake")
set(header_path "engine/core/include/nnh/version.hpp")
if(DEFINED REF)
    execute_process(COMMAND git -C "${REPO}" show "${REF}:${header_path}" RESULT_VARIABLE rc OUTPUT_VARIABLE text
                    ERROR_VARIABLE git_error)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "print_version: no ${header_path} at ${REF}: ${git_error}")
    endif()
    nnh_version_parse_text("${text}" "${REF}:${header_path}" V err)
elseif(DEFINED HEADER)
    nnh_version_parse("${HEADER}" V err)
else()
    message(FATAL_ERROR "print_version: -DHEADER=<file> or -DREPO=<dir> -DREF=<ref>")
endif()
if(NOT err STREQUAL "")
    message(FATAL_ERROR "print_version: ${err}")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -E echo "${V_STRING}")
