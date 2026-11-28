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
