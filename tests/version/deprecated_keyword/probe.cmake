# One case of the ctest version_deprecated_keyword (check.cmake runs it as `cmake -DCASE=<n> -P probe.cmake`): parses a
# call the way nnh_add_game() does (cmake/nnh_game.cmake), with test aliases in the table, and prints what it read.
cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_LIST_DIR}/../../../cmake/nnh_deprecations.cmake")
_nnh_deprecate_game_keyword(GAME_TITLE TITLE 1.3)    # a one-value keyword
_nnh_deprecate_game_keyword(STRICT STRICT_STRINGS 1.4) # an option
_nnh_deprecate_game_keyword(LANGS LANGUAGES 2.1)     # a multi-value keyword

function(probe game)
    set(options STRICT_STRINGS)
    set(one TITLE DESCRIPTION)
    set(multi SOURCES LANGUAGES)
    _nnh_deprecated_keyword_lists(options one multi)
    cmake_parse_arguments(PARSE_ARGV 1 G "${options}" "${one}" "${multi}")
    _nnh_apply_deprecated_keywords(${game} G)
    message(STATUS "probe: TITLE=[${G_TITLE}] STRICT_STRINGS=[${G_STRICT_STRINGS}] LANGUAGES=[${G_LANGUAGES}] "
                   "SOURCES=[${G_SOURCES}] GAME_TITLE=[${G_GAME_TITLE}] UNPARSED=[${G_UNPARSED_ARGUMENTS}]")
endfunction()

if(CASE STREQUAL "title")
    probe(g1 SOURCES a.cpp GAME_TITLE "My Game")
elseif(CASE STREQUAL "option")
    probe(g2 SOURCES a.cpp STRICT)
elseif(CASE STREQUAL "multi")
    probe(g3 SOURCES a.cpp LANGS en pt-BR)
elseif(CASE STREQUAL "new")
    probe(g4 SOURCES a.cpp TITLE "New" LANGUAGES en)
elseif(CASE STREQUAL "both")
    probe(g5 SOURCES a.cpp TITLE "New" GAME_TITLE "Old")
elseif(CASE STREQUAL "unknown")
    probe(g6 GAME_NAME "x" SOURCES a.cpp)
endif()
