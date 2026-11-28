# The engine's version for CMake (spec 032 FR-10, D55 item 4; spec 034 FR-1, D57): NNHGE_VERSION (numeric, so
# VERSION_LESS works) and NNHGE_VERSION_MAJOR / _MINOR / _PATCH from project(nnhge VERSION ...), NNHGE_VERSION_LABEL
# ("", "rc.N" or "dev") and NNHGE_VERSION_STRING ("1.0.0-rc.1"), all read from <nnh/version.hpp> by the top-level
# CMakeLists.txt (cmake/nnh_version_read.cmake). INTERNAL cache entries rewritten at every configure, so every folder of
# a game project sees them (also when the game adds the engine from inside a function):
#   if(NNHGE_VERSION VERSION_LESS 1.1)
#       message(FATAL_ERROR "mygame needs NNHGE 1.1 or later (found ${NNHGE_VERSION})")
#   endif()
# Included once by the engine's top-level CMakeLists.txt, right after project().

set(NNHGE_VERSION "${PROJECT_VERSION}" CACHE INTERNAL "NNHGE version")
set(NNHGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}" CACHE INTERNAL "NNHGE major version")
set(NNHGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}" CACHE INTERNAL "NNHGE minor version")
set(NNHGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}" CACHE INTERNAL "NNHGE patch version")
set(NNHGE_VERSION_LABEL "${NNHGE_HEADER_LABEL}" CACHE INTERNAL "NNHGE version label (\"\", rc.N or dev)")
set(NNHGE_VERSION_STRING "${NNHGE_HEADER_STRING}" CACHE INTERNAL "NNHGE version with its label")
message(STATUS "NNHGE ${NNHGE_VERSION_STRING}: ${PROJECT_SOURCE_DIR}")
