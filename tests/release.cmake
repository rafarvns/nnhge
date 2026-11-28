# The docs tool's and the release scripts' tests (spec 034): included by tests/CMakeLists.txt in PC presets. Registered
# only when an interpreter is found (the configure says so otherwise).
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    # FR-10, FR-14, FR-24: the stability check, the changelog draft and the checklist on fixtures (scripts/tests/data/).
    add_test(NAME docs_tool_tests COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/scripts/tests/test_docs_tool.py)
else()
    message(STATUS "NNHGE: no Python 3 found: the docs tool's tests (docs_tool_tests) are not registered")
endif()
