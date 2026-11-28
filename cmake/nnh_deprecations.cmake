# Deprecated nnh_add_game() keywords (spec 034 FR-11, D57; rules: docs/api/stability.md). A deprecated keyword still
# works for the rest of its major version: it prints a CMake deprecation warning naming its replacement and is read as
# that replacement. Removed only in the next major, after at least one minor release with the warning.
#
# The table: one _nnh_deprecate_game_keyword(<OLD> <NEW> <since>) line per deprecated keyword, below. Empty in 1.0.
#   _nnh_deprecate_game_keyword(OLD NEW since)       registers OLD as a deprecated name of NEW since release `since`
#   _nnh_deprecated_keyword_lists(<opts> <one> <multi>)  adds each OLD to the keyword list its NEW is in
#   _nnh_apply_deprecated_keywords(<game> <prefix>)  after cmake_parse_arguments: warns and moves OLD's value to NEW
# Tested by the ctests version_deprecated_keyword (tests/version/deprecated_keyword/check.cmake) and
# version_deprecated_keyword_build (a project that registers a test alias, then configures and builds).
include_guard(GLOBAL)

function(_nnh_deprecate_game_keyword old new since)
    set_property(GLOBAL APPEND PROPERTY NNH_DEPRECATED_GAME_KEYWORDS "${old}|${new}|${since}")
endfunction()

# The table (none in 1.0). Example: _nnh_deprecate_game_keyword(GAME_TITLE TITLE 1.3)

function(_nnh_deprecated_keyword_lists options_var one_var multi_var)
    get_property(table GLOBAL PROPERTY NNH_DEPRECATED_GAME_KEYWORDS)
    foreach(entry IN LISTS table)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 old)
        list(GET fields 1 new)
        foreach(var IN ITEMS ${options_var} ${one_var} ${multi_var})
            if(new IN_LIST ${var})
                list(APPEND ${var} ${old})
            endif()
        endforeach()
    endforeach()
    set(${options_var} "${${options_var}}" PARENT_SCOPE)
    set(${one_var} "${${one_var}}" PARENT_SCOPE)
    set(${multi_var} "${${multi_var}}" PARENT_SCOPE)
endfunction()

function(_nnh_apply_deprecated_keywords game prefix)
    get_property(table GLOBAL PROPERTY NNH_DEPRECATED_GAME_KEYWORDS)
    foreach(entry IN LISTS table)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 old)
        list(GET fields 1 new)
        list(GET fields 2 since)
        set(old_var ${prefix}_${old})
        # Given: a value (one-value or multi-value keyword), TRUE (an option), or listed without a value.
        set(given FALSE)
        if((DEFINED ${old_var} AND NOT "${${old_var}}" STREQUAL "FALSE") OR old IN_LIST ${prefix}_KEYWORDS_MISSING_VALUES)
            set(given TRUE)
        endif()
        if(NOT given)
            continue()
        endif()
        string(REGEX MATCH "^[0-9]+" major "${since}")
        math(EXPR next "${major} + 1")
        message(DEPRECATION "nnh_add_game(${game}): ${old} is deprecated since ${since}: use ${new} "
                            "(removed in ${next}.0)")
        if((DEFINED ${prefix}_${new} AND NOT "${${prefix}_${new}}" STREQUAL "FALSE")
           OR new IN_LIST ${prefix}_KEYWORDS_MISSING_VALUES)
            message(FATAL_ERROR "nnh_add_game(${game}): ${old} and ${new} both given: keep ${new} only")
        endif()
        if(old IN_LIST ${prefix}_KEYWORDS_MISSING_VALUES)
            list(APPEND ${prefix}_KEYWORDS_MISSING_VALUES ${new})
            set(${prefix}_KEYWORDS_MISSING_VALUES "${${prefix}_KEYWORDS_MISSING_VALUES}" PARENT_SCOPE)
        endif()
        if(DEFINED ${old_var})
            set(${prefix}_${new} "${${old_var}}" PARENT_SCOPE)
        endif()
        unset(${old_var} PARENT_SCOPE)
    endforeach()
endfunction()
