# ctest version_deprecated_keyword (spec 034 T2.2, FR-11): a deprecated nnh_add_game() keyword prints a CMake deprecation
# warning naming its replacement and is read as it; the new keywords and unknown words are untouched; old and new
# together are refused. Each case runs probe.cmake in a child (`cmake -P check.cmake`).
cmake_minimum_required(VERSION 3.25)
set(failures 0)
# case | expected output (regular expression) | expected exit: 0 or 1
set(cases
    "title|CMake (Warning [(]deprecated[)]|Deprecation Warning).*nnh_add_game[(]g1[)]: GAME_TITLE is deprecated since 1[.]3: use TITLE [(]removed in 2[.]0[)].*probe: TITLE=[[]My Game[]] .*GAME_TITLE=[[][]]|0"
    "option|nnh_add_game[(]g2[)]: STRICT is deprecated since 1[.]4: use STRICT_STRINGS.*STRICT_STRINGS=[[]TRUE[]]|0"
    "multi|nnh_add_game[(]g3[)]: LANGS is deprecated since 2[.]1: use LANGUAGES [(]removed in 3[.]0[)].*LANGUAGES=[[]en;pt-BR[]]|0"
    "new|probe: TITLE=[[]New[]] STRICT_STRINGS=[[]FALSE[]] LANGUAGES=[[]en[]]|0"
    "both|GAME_TITLE and TITLE both given: keep TITLE only|1"
    "unknown|UNPARSED=[[]GAME_NAME;x[]]|0")
foreach(c IN LISTS cases)
    string(FIND "${c}" "|" first)
    string(FIND "${c}" "|" last REVERSE)
    string(SUBSTRING "${c}" 0 ${first} name)
    math(EXPR from "${first} + 1")
    math(EXPR length "${last} - ${from}")
    string(SUBSTRING "${c}" ${from} ${length} want)
    math(EXPR from "${last} + 1")
    string(SUBSTRING "${c}" ${from} -1 want_rc)
    execute_process(COMMAND ${CMAKE_COMMAND} -DCASE=${name} -P "${CMAKE_CURRENT_LIST_DIR}/probe.cmake"
                    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
    string(REGEX REPLACE "[ \t\r\n]+" " " flat "${out}")
    if(NOT flat MATCHES "${want}" OR (want_rc EQUAL 0 AND NOT rc EQUAL 0) OR (want_rc EQUAL 1 AND rc EQUAL 0))
        message("version_deprecated_keyword: ${name}: exit ${rc}, expected ${want_rc} and \"${want}\": ${flat}")
        math(EXPR failures "${failures} + 1")
    endif()
    if(name STREQUAL "new" AND flat MATCHES "deprecated")
        message("version_deprecated_keyword: new: a warning without a deprecated keyword: ${flat}")
        math(EXPR failures "${failures} + 1")
    endif()
endforeach()
if(failures GREATER 0)
    message(FATAL_ERROR "version_deprecated_keyword: ${failures} case(s) failed")
endif()
message(STATUS "version_deprecated_keyword: PASS")
