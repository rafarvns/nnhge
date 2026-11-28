# A game project that uses a deprecated nnh_add_game() keyword (spec 034 T2.3, FR-11, AC-2): a test alias is registered
# in the table before the call, as a real entry of cmake/nnh_deprecations.cmake would be. Built by build.cmake (ctest
# version_deprecated_keyword_build, label consumer-full: one engine build).
cmake_minimum_required(VERSION 3.25)
project(deprecated_keyword_probe LANGUAGES C CXX)
add_subdirectory("${NNHGE_DIR}" _nnhge)
_nnh_deprecate_game_keyword(GAME_TITLE TITLE 1.1) # a test alias, never in the real table
nnh_add_game(dep_probe SOURCES main.cpp GAME_TITLE "Deprecated Probe")
get_target_property(_title dep_probe NNH_TITLE)
message(STATUS "dep_probe: title \"${_title}\"")
