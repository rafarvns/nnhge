# The docs tool's and the release scripts' tests (spec 034): included by tests/CMakeLists.txt in PC presets. Registered
# only when an interpreter is found (the configure says so otherwise).
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    # FR-10, FR-14, FR-24: the stability check, the changelog draft and the checklist on fixtures (scripts/tests/data/).
    add_test(NAME docs_tool_tests COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/scripts/tests/test_docs_tool.py)
    # FR-13, FR-21, FR-23: the release notes builder.
    add_test(NAME release_notes_tests
             COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/scripts/release/tests/test_release_notes.py)
else()
    message(STATUS "NNHGE: no Python 3 found: the docs tool's tests (docs_tool_tests) are not registered")
endif()
# AC-6, FR-5, FR-6, FR-16, FR-21, FR-22, FR-25: the release scripts on a scratch git repository (scripts/release/tests).
find_program(_nnh_release_sh NAMES sh bash)
find_program(_nnh_release_git NAMES git)
find_program(_nnh_release_gzip NAMES gzip)
if(_nnh_release_sh AND _nnh_release_git AND _nnh_release_gzip)
    add_test(NAME release_scripts COMMAND ${_nnh_release_sh} ${PROJECT_SOURCE_DIR}/scripts/release/tests/test_scripts.sh
                                          ${CMAKE_CURRENT_BINARY_DIR}/release_scripts)
    set_tests_properties(release_scripts PROPERTIES PASS_REGULAR_EXPRESSION "release_scripts: PASS" TIMEOUT 300)
    # FR-23, FR-26: the workflows' static rules (check_workflows.sh) on the real files and on copies breaking each rule.
    add_test(NAME release_workflows COMMAND ${_nnh_release_sh} ${PROJECT_SOURCE_DIR}/scripts/release/tests/test_workflows.sh
                                            ${CMAKE_CURRENT_BINARY_DIR}/release_workflows)
    set_tests_properties(release_workflows PROPERTIES PASS_REGULAR_EXPRESSION "release_workflows: PASS" TIMEOUT 120)
else()
    message(STATUS "NNHGE: no sh, git or gzip found: the release scripts' tests (release_scripts) are not registered")
endif()
