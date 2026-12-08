# Measuring a frame (spec 038, part A): every test of the spec in one block. Included by tests/CMakeLists.txt.

target_sources(nnh_tests PRIVATE
    debug/test_profile_scope.cpp
    gfx3d/test_submeshes.cpp
    measure/test_frame_meter.cpp
    measure/test_frame_parts.cpp
    measure/test_frame_stamps.cpp
    measure/test_headroom_run.cpp
    measure/test_headroom_search.cpp
    measure/test_slot_rule.cpp
    remote/test_probe_wire.cpp
    remote/test_remote_probe.cpp)
