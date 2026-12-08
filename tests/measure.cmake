# Measuring a frame (spec 038, part A): every test of the spec in one block. Included by tests/CMakeLists.txt.

target_sources(nnh_tests PRIVATE
    measure/test_frame_meter.cpp
    measure/test_frame_parts.cpp
    measure/test_frame_stamps.cpp
    measure/test_slot_rule.cpp)
