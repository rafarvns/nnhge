# The deterministic game-logic kit (spec 037): every test of the spec in one block. Included by tests/CMakeLists.txt.

# The engine's test runs can treat subnormal floats as zero, as the 3DS does (FR-16, Q1): NNH_SIM_SUBNORMALS=flush for a
# run (keep is the default for now: plan 037, "AC-8 report"). The mode is set through the platform contract, so the
# file is listed in the executables that link a platform library.
target_sources(nnh_tests PRIVATE framework/float_mode.cpp)
target_sources(nnh_conformance_fake PRIVATE framework/float_mode.cpp)
target_sources(nnh_conformance_pc PRIVATE framework/float_mode.cpp)

set(_kit_tests
    random/test_hash.cpp
    random/test_random.cpp
    checksum/test_checksum.cpp
    smooth/test_smooth.cpp
    smooth/test_smooth_angle.cpp
    smooth/test_smooth_flags.cpp
    smooth/test_smooth_vec2.cpp
    step_clock/test_blend.cpp
    step_clock/test_blend_values.cpp
    step_clock/test_step_clock.cpp
    logic3d/test_blend3d.cpp
    logic3d/test_logic3d.cpp
    floats/test_flush_scope.cpp
    floats/test_subnormal_watch.cpp
    determinism_example/test_self_check.cpp
    compile/kit_without_3d.cpp # AC-5: the kit without <nnh/logic3d.hpp> never brings the 3D math header
    ${PROJECT_SOURCE_DIR}/examples/determinism/self_check.cpp)
target_sources(nnh_tests PRIVATE ${_kit_tests})
# The tests compare bits with their own float expressions: no fused multiply-add (as the kit's notes tell games).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_kit_tests} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()

# The contract's float area against every platform (AC-6); the simulator's default and its opt-out on the PC one.
target_sources(nnh_conformance_fake PRIVATE platform_conformance/test_float_env.cpp)
target_sources(nnh_conformance_pc PRIVATE platform_conformance/test_float_env.cpp
                                          platform_conformance/test_float_env_pc.cpp)

# AC-4: a struct without a feed function cannot be folded whole; with one it compiles.
if(NOT MSVC)
    set(_kit_check ${CMAKE_CXX_COMPILER} -std=c++20 -fsyntax-only -Wall -Wextra -I${PROJECT_SOURCE_DIR}/engine/core/include)
    set(_kit_case ${CMAKE_CURRENT_SOURCE_DIR}/compile/checksum_padded_struct.cpp)
    add_test(NAME checksum_fed_struct_compiles COMMAND ${_kit_check} -Werror -DNNH_EXPECT_OK ${_kit_case})
    add_test(NAME checksum_rejects_a_padded_struct COMMAND ${_kit_check} ${_kit_case})
    set_tests_properties(checksum_rejects_a_padded_struct PROPERTIES WILL_FAIL TRUE)
    add_test(NAME checksum_explains_a_padded_struct COMMAND ${_kit_check} ${_kit_case})
    set_tests_properties(checksum_explains_a_padded_struct PROPERTIES
                         PASS_REGULAR_EXPRESSION "feed its members one by one")
endif()

# The example in the simulator (AC-7, AC-9): its self-check, its console scripts played with --pc, and the subnormal
# walk (the raw smoother warns with its frame number; the same walk with nnh::smooth does not).
if(TARGET determinism AND NNH_PLATFORM STREQUAL "pc" AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(_kit_env "SDL_VIDEO_DRIVER=offscreen;SDL_RENDER_DRIVER=software;NNH_SIM_RENDERER=sdl;SDL_AUDIO_DRIVER=dummy")
    get_filename_component(_kit_preset ${CMAKE_BINARY_DIR} NAME)
    add_test(NAME determinism_self_check_pc COMMAND determinism)
    set_tests_properties(determinism_self_check_pc PROPERTIES
        ENVIRONMENT "${_kit_env};DETERMINISM_DEMO=check;NNH_EXIT_AFTER_FRAMES=20"
        PASS_REGULAR_EXPRESSION "determinism: PASS 56A3FAFD" FAIL_REGULAR_EXPRESSION "determinism: FAIL|\\] E " TIMEOUT 120)
    foreach(_script check probe subnormals)
        add_test(NAME determinism_${_script}_script_pc
                 COMMAND $<TARGET_FILE:nnh> run determinism --pc --no-build --script examples/determinism/tests/${_script}.nnhs
                 WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
        set_tests_properties(determinism_${_script}_script_pc PROPERTIES
            ENVIRONMENT "${_kit_env};NNH_PRESET=${_kit_preset};NNH_SIM_SUBNORMALS=flush"
            PASS_REGULAR_EXPRESSION "nnh: PASS" FAIL_REGULAR_EXPRESSION "nnh: FAIL" TIMEOUT 300
            RESOURCE_LOCK nnh_remote_port)
    endforeach()
    # The check script with the host's own floats too: the same sums (the kit's helpers never meet a subnormal).
    add_test(NAME determinism_check_script_kept_pc
             COMMAND $<TARGET_FILE:nnh> run determinism --pc --no-build --script examples/determinism/tests/check.nnhs
             WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    set_tests_properties(determinism_check_script_kept_pc PROPERTIES
        ENVIRONMENT "${_kit_env};NNH_PRESET=${_kit_preset};NNH_SIM_SUBNORMALS=keep"
        PASS_REGULAR_EXPRESSION "nnh: PASS" FAIL_REGULAR_EXPRESSION "nnh: FAIL" TIMEOUT 300
        RESOURCE_LOCK nnh_remote_port)
    # The walk without nnh, as the console computes (flush): the warning's text and frame, and none for the smooth half.
    add_test(NAME determinism_subnormals COMMAND determinism)
    set_tests_properties(determinism_subnormals PROPERTIES
        ENVIRONMENT "${_kit_env};DETERMINISM_DEMO=walk;NNH_EXIT_AFTER_FRAMES=1210;NNH_SIM_SUBNORMALS=flush"
        PASS_REGULAR_EXPRESSION "frame [0-9]+: a float result was too small for the 3DS and became 0.*walk: smooth end bits 00000000 landed 60"
        FAIL_REGULAR_EXPRESSION "\\] E " TIMEOUT 120)
    # With the host's own floats (keep) the raw walk goes on down through subnormals: the watch reports it there
    # too, and the walk ends on another value than the console's (bits 00000002).
    add_test(NAME determinism_subnormals_kept COMMAND determinism)
    set_tests_properties(determinism_subnormals_kept PROPERTIES
        ENVIRONMENT "${_kit_env};DETERMINISM_DEMO=walk;NNH_EXIT_AFTER_FRAMES=1210;NNH_SIM_SUBNORMALS=keep"
        PASS_REGULAR_EXPRESSION "frame [0-9]+: a float was too small for the 3DS, which reads it as 0.*walk: raw end bits 00000002"
        FAIL_REGULAR_EXPRESSION "\\] E " TIMEOUT 120)
endif()
