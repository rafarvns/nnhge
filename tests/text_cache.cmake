# Cheap static 2D: cached text and textures that change (spec 039, part A): every test of the spec in one block.
# Included by tests/CMakeLists.txt.

target_sources(nnh_tests PRIVATE
    gfx/test_texture_pixels.cpp
    platform_fake/test_texture_update_fake.cpp
    text_cache/test_span_alloc.cpp
    text_cache/test_strip_packer.cpp
    text_cache/test_capacity.cpp
    text_cache/test_compose.cpp
    text_cache/test_line_strips.cpp
    text_cache/test_text_cache.cpp
    text_cache/test_cache_draw.cpp
    text_cache/test_cache_follow.cpp
    text_cache/test_cache_pixels.cpp)

# PC platform: texture_update and texture_read_alpha (T1.5), against the simulator offscreen.
if(TARGET nnh_conformance_pc)
    target_sources(nnh_conformance_pc PRIVATE platform_conformance/test_texture_update_pc.cpp)
endif()

# FR-16 (AC-12): a program that uses neither feature links neither. Release on the PC (the engines

# FR-16 (AC-12): a program that uses neither feature links neither. Release on the PC (the engine's Debug tools draw
# text): hello holds no text cache, no texture update and no text counter.
if(NNH_PLATFORM STREQUAL "pc" AND CMAKE_BUILD_TYPE STREQUAL "Release" AND CMAKE_NM AND TARGET hello)
    add_test(NAME hello_links_no_text_cache_or_texture_update
             COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DFILE=$<TARGET_FILE:hello>
                     "-DFORBIDDEN=TextCache;texture_update;update_texture;create_texture;texture_read_alpha;g_text_epoch;cache_compose"
                     -P ${PROJECT_SOURCE_DIR}/cmake/nnh_symbol_check.cmake)
    set_tests_properties(hello_links_no_text_cache_or_texture_update PROPERTIES PASS_REGULAR_EXPRESSION "symbol check: PASS")
endif()

# The examples in the simulator (AC-2, AC-8, AC-9): the pixels self-check alone, and the console scripts played with --pc.
if(NNH_PLATFORM STREQUAL "pc" AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(_tc_env "SDL_VIDEO_DRIVER=offscreen;SDL_RENDER_DRIVER=software;NNH_SIM_RENDERER=sdl;SDL_AUDIO_DRIVER=dummy")
    get_filename_component(_tc_preset ${CMAKE_BINARY_DIR} NAME)
    if(TARGET pixels)
        add_test(NAME pixels_self_check_pc COMMAND pixels)
        set_tests_properties(pixels_self_check_pc PROPERTIES
            ENVIRONMENT "${_tc_env};PIXELS_DEMO=check;NNH_EXIT_AFTER_FRAMES=300"
            PASS_REGULAR_EXPRESSION "pixels: PASS FBD3587B" FAIL_REGULAR_EXPRESSION "pixels: FAIL|\\] E " TIMEOUT 120)
    endif()
    foreach(_pair "pixels;check" "pixels;bench" "text;cached" "text;cached_bench")
        list(GET _pair 0 _game)
        list(GET _pair 1 _script)
        if(TARGET ${_game})
            add_test(NAME ${_game}_${_script}_script_pc
                     COMMAND $<TARGET_FILE:nnh> run ${_game} --pc --no-build --script examples/${_game}/tests/${_script}.nnhs
                     WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
            set_tests_properties(${_game}_${_script}_script_pc PROPERTIES
                ENVIRONMENT "${_tc_env};NNH_PRESET=${_tc_preset}"
                PASS_REGULAR_EXPRESSION "nnh: PASS" FAIL_REGULAR_EXPRESSION "nnh: FAIL" TIMEOUT 300
                RESOURCE_LOCK nnh_remote_port)
        endif()
    endforeach()
endif()
