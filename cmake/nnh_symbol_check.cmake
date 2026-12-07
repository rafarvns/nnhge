# A program's symbols must not include some names (spec 036 AC-7, FR-17: what a game doesn't call isn't linked).
# Run as a script:
#   cmake -DNM=<nm> -DFILE=<program> -DFORBIDDEN="name1;name2" -P nnh_symbol_check.cmake
# Prints "symbol check: PASS" or names every forbidden symbol found and fails.

if(NOT NM OR NOT FILE)
    message(FATAL_ERROR "nnh_symbol_check: NM and FILE are required")
endif()
execute_process(COMMAND ${NM} -C ${FILE} OUTPUT_VARIABLE _symbols ERROR_VARIABLE _error RESULT_VARIABLE _result)
if(NOT _result EQUAL 0)
    message(FATAL_ERROR "nnh_symbol_check: ${NM} failed: ${_error}")
endif()
string(LENGTH "${_symbols}" _length)
if(_length LESS 1000)
    message(FATAL_ERROR "nnh_symbol_check: ${FILE} has almost no symbols (stripped?)")
endif()
set(_found "")
foreach(_name IN LISTS FORBIDDEN)
    string(FIND "${_symbols}" "${_name}" _at)
    if(NOT _at EQUAL -1)
        list(APPEND _found ${_name})
    endif()
endforeach()
if(_found)
    message(FATAL_ERROR "symbol check: FAIL: ${FILE} links ${_found}")
endif()
message(STATUS "symbol check: PASS (none of ${FORBIDDEN})")
