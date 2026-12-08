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
