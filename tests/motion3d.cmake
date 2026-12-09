# 3D motion and collision (spec 042): every test of the spec in one block. Included by tests/CMakeLists.txt.

set(_motion3d_tests
    collision3d/test_casts3d.cpp
    collision3d/test_overlaps3d.cpp
    collision3d/test_raycast3d.cpp
    collision3d/test_sphere_view.cpp
    data_assets/test_data_vec3.cpp
    curve/test_curve_create.cpp
    curve/test_curve_cursor.cpp
    curve/test_curve_distance.cpp
    curve/test_curve_frame.cpp
    curve/test_curve_nearest.cpp
    curve/test_curve_segment.cpp
    curve/test_curve_shape.cpp
    tween/test_tween3d.cpp
    tween/tween_light_check.cpp # AC-7: <nnh/tween.hpp> alone leaves Vec3 and Quat incomplete
)
target_sources(nnh_tests PRIVATE ${_motion3d_tests})

# The curve fuzz target (T2.4): a mini-fuzz in nnh_tests, libFuzzer + ASan on Linux.
target_sources(nnh_fuzz_targets PRIVATE fuzz/fuzz_curve_ops.cpp)
target_sources(nnh_tests PRIVATE fuzz/test_fuzz_curve_ops.cpp)
if(NNH_BUILD_FUZZERS)
    add_executable(fuzz_curve_ops fuzz/libfuzzer_curve_ops.cpp)
    target_link_libraries(fuzz_curve_ops PRIVATE nnh_fuzz_targets)
    target_compile_options(fuzz_curve_ops PRIVATE -fsanitize=fuzzer,address)
    target_link_options(fuzz_curve_ops PRIVATE -fsanitize=fuzzer,address)
endif()
# The tests compare bits with their own float expressions: no fused multiply-add.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_motion3d_tests} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()

# The example in the simulator (AC-9, AC-10): the self-check with 3D drawing off, and the console scripts with --pc
# (the check script with the console's float mode and with the host's: the same lines).
if(TARGET rail AND NNH_PLATFORM STREQUAL "pc" AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(_rail_env "SDL_VIDEO_DRIVER=offscreen;SDL_RENDER_DRIVER=software;NNH_SIM_RENDERER=sdl;SDL_AUDIO_DRIVER=dummy")
    get_filename_component(_rail_preset ${CMAKE_BINARY_DIR} NAME)
    add_test(NAME rail_self_check_pc COMMAND rail)
    set_tests_properties(rail_self_check_pc PROPERTIES
        ENVIRONMENT "${_rail_env};RAIL_DEMO=check;NNH_EXIT_AFTER_FRAMES=5"
        PASS_REGULAR_EXPRESSION "rail: PASS 394CAD74" FAIL_REGULAR_EXPRESSION "rail: FAIL|\\] E " TIMEOUT 120)
    foreach(_mode flush keep)
        add_test(NAME rail_check_script_${_mode}_pc
                 COMMAND $<TARGET_FILE:nnh> run rail --pc --no-build --script examples/rail/tests/check.nnhs
                 WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
        set_tests_properties(rail_check_script_${_mode}_pc PROPERTIES
            ENVIRONMENT "${_rail_env};NNH_PRESET=${_rail_preset};NNH_SIM_SUBNORMALS=${_mode}"
            PASS_REGULAR_EXPRESSION "nnh: PASS" FAIL_REGULAR_EXPRESSION "nnh: FAIL" TIMEOUT 300
            RESOURCE_LOCK nnh_remote_port)
    endforeach()
endif()
