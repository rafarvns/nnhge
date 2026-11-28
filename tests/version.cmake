# The engine's version and the deprecation rules (spec 034 stages 1 and 2): included by tests/CMakeLists.txt.

# FR-1, FR-2: the C++ values against the version this configure read from the header.
target_sources(nnh_tests PRIVATE core/test_version.cpp app/test_version_line.cpp)
set_source_files_properties(core/test_version.cpp PROPERTIES COMPILE_DEFINITIONS
    "NNH_TEST_CMAKE_VERSION_MAJOR=${NNHGE_VERSION_MAJOR};NNH_TEST_CMAKE_VERSION_MINOR=${NNHGE_VERSION_MINOR};NNH_TEST_CMAKE_VERSION_PATCH=${NNHGE_VERSION_PATCH};NNH_TEST_CMAKE_VERSION_LABEL=\"${NNHGE_VERSION_LABEL}\";NNH_TEST_CMAKE_VERSION_STRING=\"${NNHGE_VERSION_STRING}\"")

# FR-1, FR-3, FR-5: the header parser on good and bad headers, the real header against this build, the top-level path.
add_test(NAME version_read
         COMMAND ${CMAKE_COMMAND} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/version_read
                 -DREAL_HEADER=${PROJECT_SOURCE_DIR}/engine/core/include/nnh/version.hpp
                 "-DBUILD_STRING=${NNHGE_VERSION_STRING}" "-DBUILD_VERSION=${NNHGE_VERSION}"
                 "-DGENERATOR=${CMAKE_GENERATOR}" "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/version/read_check.cmake)
set_tests_properties(version_read PROPERTIES PASS_REGULAR_EXPRESSION "version_read: PASS" TIMEOUT 120)

if(NOT MSVC)
    # FR-2, AC-1: the header alone on the include path (a folder holding only it), every warning an error.
    set(_version_alone "${CMAKE_CURRENT_BINARY_DIR}/version_alone")
    configure_file(${PROJECT_SOURCE_DIR}/engine/core/include/nnh/version.hpp ${_version_alone}/include/nnh/version.hpp
                   COPYONLY)
    set(_version_cxx ${CMAKE_CXX_COMPILER} -std=c++20 -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME version_header_alone
             COMMAND ${_version_cxx} -I${_version_alone}/include ${CMAKE_CURRENT_SOURCE_DIR}/version/alone.cpp
                     -o ${_version_alone}/alone${CMAKE_EXECUTABLE_SUFFIX})
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # glibc's major()/minor() macros included first (plan "Public API").
        add_test(NAME version_glibc_macros
                 COMMAND ${_version_cxx} -I${_version_alone}/include ${CMAKE_CURRENT_SOURCE_DIR}/version/glibc_macros.cpp
                         -o ${_version_alone}/glibc_macros)
    endif()
endif()

# FR-11, AC-2: NNH_DEPRECATED warns at each use with its message, and only at uses (the host compiler here; devkitARM's
# at stage ends and in scripts/vm_check.sh final).
find_program(_nnh_sh NAMES sh bash)
if(_nnh_sh AND NOT MSVC)
    add_test(NAME version_deprecated
             COMMAND ${_nnh_sh} ${CMAKE_CURRENT_SOURCE_DIR}/version/check_deprecated.sh ${CMAKE_CXX_COMPILER}
                     ${PROJECT_SOURCE_DIR}/engine/core/include ${CMAKE_CURRENT_BINARY_DIR}/version_deprecated)
    set_tests_properties(version_deprecated PROPERTIES PASS_REGULAR_EXPRESSION "version_deprecated: PASS")
endif()
# Deprecated nnh_add_game() keywords: the table's functions (cmake -P), then a project that uses one and builds (one
# engine build: label consumer-full, like spec 032's full ways).
add_test(NAME version_deprecated_keyword
         COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/version/deprecated_keyword/check.cmake)
set_tests_properties(version_deprecated_keyword PROPERTIES PASS_REGULAR_EXPRESSION "version_deprecated_keyword: PASS")
set(_version_build_args -DENGINE=${PROJECT_SOURCE_DIR} -DWORK=${PROJECT_BINARY_DIR}/consumer/deprecated_keyword
    "-DGENERATOR=${CMAKE_GENERATOR}" "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}" "-DC_COMPILER=${CMAKE_C_COMPILER}"
    "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}" "-DBUILD_TYPE=${CMAKE_BUILD_TYPE}")
include(FetchContent)
foreach(_sdl nnh_sdl3_prebuilt nnh_sdl3) # the parent's SDL3 download: no network in the test
    FetchContent_GetProperties(${_sdl})
    if(${_sdl}_SOURCE_DIR)
        list(APPEND _version_build_args "-DSDL3_SOURCE=${${_sdl}_SOURCE_DIR}")
    endif()
endforeach()
add_test(NAME version_deprecated_keyword_build
         COMMAND ${CMAKE_COMMAND} ${_version_build_args} -P ${CMAKE_CURRENT_SOURCE_DIR}/version/deprecated_keyword/build.cmake)
set_tests_properties(version_deprecated_keyword_build PROPERTIES LABELS consumer-full TIMEOUT 1200 RESOURCE_LOCK consumer
                     PASS_REGULAR_EXPRESSION "version_deprecated_keyword_build: PASS")
