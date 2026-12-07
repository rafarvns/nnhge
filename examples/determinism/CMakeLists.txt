nnh_add_game(determinism
    SOURCES main.cpp bench.cpp determinism_scene.cpp fp_probe.cpp self_check.cpp star_field.cpp subnormal_walk.cpp
    TITLE "NNHGE Determinism"
    DESCRIPTION "Seeded randomness, landing smoothers, checksums, step clocks"
    AUTHOR "NNHGE contributors")
# The game's own float expressions (the self-check, the scene's world, the walk): no fused multiply-add, so the sums
# are the same on every compiler and on the 3DS (docs/guides/determinism.md lists the options a game must not use).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(determinism_scene.cpp self_check.cpp star_field.cpp subnormal_walk.cpp fp_probe.cpp
                                PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
