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
    dialogue/test_queue_scene.cpp
    dialogue/test_cinematic_bars.cpp
    dialogue/test_cinematic.cpp
    dialogue/test_subtitle.cpp
    dialogue/test_dialogue_alloc.cpp)

# AC-7 (FR-17): a program that uses only the queue links none of the text drawing, the subtitle or the cinematic mode.
# Release on the PC: the engine's own Debug tools draw text, so only a Release program says what the queue brings.
if(NNH_PLATFORM STREQUAL "pc" AND CMAKE_BUILD_TYPE STREQUAL "Release" AND CMAKE_NM)
    nnh_add_game(dialogue_queue_only
        SOURCES link/dialogue_queue_only.cpp
        TITLE "Dialogue queue only"
        DESCRIPTION "spec 036 link check"
        AUTHOR "NNHGE contributors")
    add_test(NAME dialogue_queue_only_links_no_drawing
             COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DFILE=$<TARGET_FILE:dialogue_queue_only>
                     "-DFORBIDDEN=Cinematic;draw_subtitle;draw_text_layout;bar_rects;fill_rect"
                     -P ${PROJECT_SOURCE_DIR}/cmake/nnh_symbol_check.cmake)
    set_tests_properties(dialogue_queue_only_links_no_drawing PROPERTIES PASS_REGULAR_EXPRESSION "symbol check: PASS")
endif()

# The example in the simulator (AC-7, AC-8): its self-check alone, with and without audio output (lines are timed from
# the clips' sample frames, not from the output), and its console scripts played with --pc.
if(TARGET dialogue AND NNH_PLATFORM STREQUAL "pc" AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(_dialogue_env "SDL_VIDEO_DRIVER=offscreen;SDL_RENDER_DRIVER=software;NNH_SIM_RENDERER=sdl")
    get_filename_component(_dialogue_preset ${CMAKE_BINARY_DIR} NAME)
    foreach(_audio dummy none)
        add_test(NAME dialogue_self_check_${_audio}_pc COMMAND dialogue)
        set_tests_properties(dialogue_self_check_${_audio}_pc PROPERTIES
            ENVIRONMENT "${_dialogue_env};SDL_AUDIO_DRIVER=${_audio};DIALOGUE_DEMO=check;NNH_EXIT_AFTER_FRAMES=700"
            PASS_REGULAR_EXPRESSION "dialogue: PASS 30B775F9" FAIL_REGULAR_EXPRESSION "dialogue: FAIL|\] E " TIMEOUT 120)
    endforeach()
    foreach(_script check bench)
        add_test(NAME dialogue_${_script}_script_pc
                 COMMAND $<TARGET_FILE:nnh> run dialogue --pc --no-build --script examples/dialogue/tests/${_script}.nnhs
                 WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
        set_tests_properties(dialogue_${_script}_script_pc PROPERTIES
            ENVIRONMENT "${_dialogue_env};SDL_AUDIO_DRIVER=dummy;NNH_PRESET=${_dialogue_preset}"
            PASS_REGULAR_EXPRESSION "nnh: PASS" FAIL_REGULAR_EXPRESSION "nnh: FAIL" TIMEOUT 300
            RESOURCE_LOCK nnh_remote_port)
    endforeach()
endif()
