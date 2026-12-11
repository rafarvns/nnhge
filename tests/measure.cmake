# Measuring a frame (spec 038, part A): every test of the spec in one block. Included by tests/CMakeLists.txt.

target_sources(nnh_tests PRIVATE
    debug/test_frame_page.cpp
    debug/test_profile_scope.cpp
    gfx3d/test_submeshes.cpp
    measure/test_frame_meter.cpp
    measure/test_frame_parts.cpp
    measure/test_frame_stamps.cpp
    measure/test_headroom_run.cpp
    measure/test_headroom_search.cpp
    measure/test_new_count.cpp
    measure/test_slot_rule.cpp
    memory/test_region_reserved.cpp
    remote/test_probe_wire.cpp
    remote/test_remote_probe.cpp)

# PC platform: spec 038's contract queries (T1.4, T3.2, T6.2).
if(TARGET nnh_conformance_pc)
    target_sources(nnh_conformance_pc PRIVATE platform_conformance/test_measure_pc.cpp)
endif()

# A game with its own operator new (T5.2, AC-7): links without COUNT_NEW and feeds the count through note_new().
add_executable(count_new_own_operator measure/own_operator_new.cpp)
target_link_libraries(count_new_own_operator PRIVATE nnh::core nnh::platform_fake)
nnh_engine_options(count_new_own_operator)
add_test(NAME count_new_own_operator COMMAND count_new_own_operator)
set_tests_properties(count_new_own_operator PROPERTIES PASS_REGULAR_EXPRESSION "own operator new: [0-9]+ news, PASS")

# The COUNT_NEW hook keeps the nothrow contract (review 2026-12-07): an allocation it can't serve returns null.
add_executable(count_new_nothrow measure/count_new_nothrow.cpp)
target_link_libraries(count_new_nothrow PRIVATE nnh::count_new nnh::core nnh::platform_fake)
nnh_engine_options(count_new_nothrow)
add_test(NAME count_new_nothrow COMMAND count_new_nothrow)
set_tests_properties(count_new_nothrow PROPERTIES PASS_REGULAR_EXPRESSION "count_new nothrow: PASS"
                     ENVIRONMENT "ASAN_OPTIONS=allocator_may_return_null=1")

# Spec 026 AC-9 kept by spec 038's VRAM query (found by the 1.0.0-rc.1 checklist): region_reserved() asks whether 3D
# is on, and a 2D game must still link no 3D code. Release on the PC, as scripts/check_no_3d_symbols.sh.
if(NNH_PLATFORM STREQUAL "pc" AND CMAKE_BUILD_TYPE STREQUAL "Release" AND CMAKE_NM AND TARGET hello)
    add_test(NAME hello_links_no_3d
             COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DFILE=$<TARGET_FILE:hello>
                     "-DFORBIDDEN=raster3d::;video3d_init;begin_3d;draw_3d;mesh_create;gfx3d::"
                     -P ${PROJECT_SOURCE_DIR}/cmake/nnh_symbol_check.cmake)
    set_tests_properties(hello_links_no_3d PROPERTIES PASS_REGULAR_EXPRESSION "symbol check: PASS")
endif()

# The examples' scripts in the simulator (AC-3, AC-7, AC-8): measured only, so they pass on any PC.
if(NNH_PLATFORM STREQUAL "pc" AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(_me_env "SDL_VIDEO_DRIVER=offscreen;SDL_RENDER_DRIVER=software;NNH_SIM_RENDERER=sdl;SDL_AUDIO_DRIVER=dummy")
    get_filename_component(_me_preset ${CMAKE_BINARY_DIR} NAME)
    foreach(_pair "foundation;news" "models;probe" "models;vram")
        list(GET _pair 0 _game)
        list(GET _pair 1 _script)
        if(TARGET ${_game})
            add_test(NAME ${_game}_${_script}_script_pc
                     COMMAND $<TARGET_FILE:nnh> run ${_game} --pc --no-build --script examples/${_game}/tests/${_script}.nnhs
                     WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
            set_tests_properties(${_game}_${_script}_script_pc PROPERTIES
                ENVIRONMENT "${_me_env};NNH_PRESET=${_me_preset}"
                PASS_REGULAR_EXPRESSION "nnh: PASS" FAIL_REGULAR_EXPRESSION "nnh: FAIL" TIMEOUT 300
                RESOURCE_LOCK nnh_remote_port)
        endif()
    endforeach()
endif()
