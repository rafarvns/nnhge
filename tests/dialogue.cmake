# Dialogue lines and cutscene presentation (spec 036, part A): every test of the spec in one block. Included by
# tests/CMakeLists.txt.

target_sources(nnh_tests PRIVATE
    text/test_text_window.cpp
    text/test_measure_lines.cpp
    ui/test_ui_reveal_chars.cpp
    dialogue/test_line_timing.cpp
    dialogue/test_text_ring.cpp
    dialogue/test_queue.cpp
    dialogue/test_queue_events.cpp
    dialogue/test_queue_voice.cpp
    dialogue/test_queue_scene.cpp)
