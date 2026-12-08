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
