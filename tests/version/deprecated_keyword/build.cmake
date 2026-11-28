# ctest version_deprecated_keyword_build (spec 034 T2.3, FR-11, AC-2; label consumer-full): a project using a deprecated
# nnh_add_game() keyword configures with a CMake deprecation warning naming the replacement, reads it as that keyword,
# and builds.
#   cmake -DENGINE=<engine> -DWORK=<dir> -DGENERATOR=... -DMAKE_PROGRAM=... -DC_COMPILER=... -DCXX_COMPILER=...
#         -DBUILD_TYPE=... [-DSDL3_SOURCE=<dir>] -P build.cmake
cmake_minimum_required(VERSION 3.25)
set(sdl "")
if(SDL3_SOURCE) # the parent's SDL3 download: no network
    set(sdl "-DFETCHCONTENT_SOURCE_DIR_NNH_SDL3_PREBUILT=${SDL3_SOURCE}" "-DFETCHCONTENT_SOURCE_DIR_NNH_SDL3=${SDL3_SOURCE}")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -S "${CMAKE_CURRENT_LIST_DIR}/project" -B "${WORK}" -G "${GENERATOR}"
                        "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}" "-DCMAKE_C_COMPILER=${C_COMPILER}"
                        "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}" "-DCMAKE_BUILD_TYPE=${BUILD_TYPE}" "-DNNHGE_DIR=${ENGINE}"
                        -DNNH_CCACHE= ${sdl}
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
string(REGEX REPLACE "[ \t\r\n]+" " " flat "${out}")
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "version_deprecated_keyword_build: configure failed (${rc}): ${flat}")
endif()
if(NOT flat MATCHES "CMake (Warning [(]deprecated[)]|Deprecation Warning).*nnh_add_game[(]dep_probe[)]: GAME_TITLE is deprecated since 1[.]1: use TITLE")
    message(FATAL_ERROR "version_deprecated_keyword_build: no deprecation warning in the configure: ${flat}")
endif()
if(NOT flat MATCHES "dep_probe: title \"Deprecated Probe\"")
    message(FATAL_ERROR "version_deprecated_keyword_build: GAME_TITLE was not read as TITLE: ${flat}")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} --build "${WORK}" --target dep_probe RESULT_VARIABLE rc OUTPUT_VARIABLE out
                ERROR_VARIABLE out)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "version_deprecated_keyword_build: the game did not build (${rc}): ${out}")
endif()
message(STATUS "version_deprecated_keyword_build: PASS")
