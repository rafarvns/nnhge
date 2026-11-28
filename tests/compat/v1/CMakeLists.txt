# The frozen 1.x compatibility check (spec 034 FR-12, AC-4; README.md): compile-only sources using the main entry
# points of every stable header, built with the examples (NNH_BUILD_EXAMPLES: every repository preset, PC and 3DS; a
# game project never builds it). An OBJECT library: compiled, never linked or run. Deprecation warnings are allowed;
# anything else that stops it compiling breaks the 1.x promise.
set(_nnh_compat_v1_sources
    v1_core.cpp
    v1_input.cpp
    v1_draw.cpp
    v1_audio.cpp
    v1_data.cpp
    v1_world.cpp
    v1_entities.cpp
    v1_motion.cpp
    v1_ui.cpp
    v1_math.cpp
    # README.md: frozen at v1.0.0 (change only in a major; adding a file for a new header is allowed)
)
if(NNH_PLATFORM STREQUAL "3ds")
    list(APPEND _nnh_compat_v1_sources v1_3ds.cpp) # the 3DS extension headers
endif()
add_library(nnh_compat_v1 OBJECT ${_nnh_compat_v1_sources})
target_link_libraries(nnh_compat_v1 PRIVATE nnh::engine)
target_compile_features(nnh_compat_v1 PRIVATE cxx_std_20)
