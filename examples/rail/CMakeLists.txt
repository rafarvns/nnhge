nnh_add_game(rail
    SOURCES main.cpp bench.cpp rail_draw.cpp rail_scene.cpp self_check.cpp track.cpp
    DATA_SCHEMA course_types.cpp   # the course type: Vec3 points, stretches, markers with model references (spec 042)
    ASSETS assets                  # courses/*.course, models/*.gltf + .bin (from examples/models), art/ship.png
    COUNT_NEW                      # operator new counted in Debug/Development: the self-check's 0
    TITLE "NNHGE Rail"
    DESCRIPTION "3D curves, a cursor along them, shots and touches tested against spheres"
    AUTHOR "NNHGE contributors")
# The self-check's and the scene's float work without fused multiply-add: the console prints the PC's bits.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(self_check.cpp rail_scene.cpp rail_draw.cpp track.cpp PROPERTIES
                                COMPILE_OPTIONS -ffp-contract=off)
endif()
