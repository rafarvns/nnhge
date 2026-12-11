# nnh::core — the portable engine. Never depends on a system SDK.
# Sources are listed explicitly (no file(GLOB)); see docs/tech/cmake.md.

# Platform contract: what every platform library implements and nnh::core calls.
add_library(nnh_core_contract INTERFACE)
add_library(nnh::core_contract ALIAS nnh_core_contract)
target_include_directories(nnh_core_contract INTERFACE contract include)

# The core's sources are an OBJECT library; the static library nnh::core (libnnh_core.a) is archived from it in
# engine/core/archive/, whose folder makes 3DS presets write the archive's object list to a response file
# (spec 032 FR-19, D55 item 9). Sources, per-file options and usage requirements stay here.
add_library(nnh_core_objects OBJECT
    src/animation/animator.cpp
    src/animation/animator_rebind.cpp
    src/animation/animator_advance.cpp
    src/animation/animator_notices.cpp
    src/animation/animator_queries.cpp
    src/animation/animator_state.cpp
    src/animation/animator_walk.cpp
    src/animation/sprite_clips.cpp
    src/animation/sprite_copy.cpp
    src/animation/sprite_frames.cpp
    src/animation/sprite_layout.cpp
    src/animation/sprite_library.cpp
    src/animation/sprite_load.cpp
    src/animation/sprite_reload.cpp
    src/animation/sprite_reload_table.cpp
    src/animation/sprite_markers.cpp
    src/animation/sprite_sequence.cpp
    src/animation/sprite_states.cpp
    src/animation/sprite_validate.cpp
    src/app/app.cpp
    src/app/data_folder.cpp
    src/app/dev_pause.cpp
    src/app/pause_state.cpp
    src/audio/audio_hold.cpp
    src/debug/debug_held.cpp
    src/debug/dev_controls.cpp
    src/debug/overlay_pages.cpp
    src/gfx/gfx_replay.cpp
    src/collision/aabb.cpp
    src/collision/grid.cpp
    src/collision/grid_move.cpp
    src/collision/grid_query.cpp
    src/core/crc32.cpp
    src/core/crc32_update.cpp
    src/core/input_hooks.cpp
    src/core/shutdown_hooks.cpp
    src/crash/crash.cpp
    src/crash/report.cpp
    src/data/data_apply.cpp
    src/data/data_index.cpp
    src/data/data_list.cpp
    src/data/data_reload.cpp
    src/data/data_load.cpp
    src/data/data_validate.cpp
    src/data/enum_names.cpp
    src/data/index_validate.cpp
    src/data/schema_check.cpp
    src/data/schema_size.cpp
    src/data/schema_fingerprint.cpp
    src/data/schema_registry.cpp
    src/data/schema_write.cpp
    src/assets/asset_index.cpp
    src/audio/audio.cpp
    src/audio/mix.cpp
    src/audio/duck.cpp
    src/audio/duck_api.cpp
    src/audio/mix_frame.cpp
    src/audio/voice_fade.cpp
    src/audio/channel.cpp
    src/audio/sound_facts.cpp
    src/audio/sound_info.cpp
    src/audio/music.cpp
    src/audio/music_slots.cpp
    src/audio/music_fill.cpp
    src/audio/music_memory.cpp
    src/audio/music_track.cpp
    src/audio/ogg_pages.cpp
    src/audio/ogg_reader.cpp
    src/audio/ogg_seek.cpp
    src/audio/sound_decode.cpp
    src/audio/sounds.cpp
    src/audio/sound_reload.cpp
    src/audio/music_reload.cpp
    src/audio/voice_api.cpp
    src/audio/voice_table.cpp
    src/audio/wav_reader.cpp
    src/audio/wav_stream.cpp
    src/assets/asset_path.cpp
    src/assets/assets.cpp
    src/debug/debug.cpp
    src/debug/debug_list.cpp
    src/debug/debug_pass.cpp
    src/debug/overlay.cpp
    src/debug/profiler.cpp
    src/events/bus.cpp
    src/events/event_queue.cpp
    src/events/subscriber_table.cpp
    src/events/subscription.cpp
    src/fs/files.cpp
    src/fs/path.cpp
    src/fs/save.cpp
    src/fs/save_format.cpp
    src/gfx/draw2d.cpp
    src/gfx/draw_text.cpp
    src/gfx/gfx.cpp
    src/gfx/gfx_frame.cpp
    src/gfx/image_registry_default.cpp
    src/gfx/stereo_layers.cpp
    src/gfx/texture_table.cpp
    src/gfx/tile_batches.cpp
    src/gfx/textures.cpp
    src/gfx/texture_reload.cpp
    src/input/dpad_mirror.cpp
    src/input/input.cpp
    src/input/input_block.cpp
    src/input/stick.cpp
    src/log/engine_channels.cpp
    src/log/file_sink.cpp
    src/log/format.cpp
    src/log/log.cpp
    src/memory/memory.cpp
    src/result/error.cpp
    src/scene/scene_attachments.cpp
    src/scene/scene_notify.cpp
    src/scene/scene_stack.cpp
    src/scene/scenes.cpp
    src/remote/remote_input.cpp
    src/remote/remote_live.cpp
    src/remote/remote_reader.cpp
    src/remote/remote_schedule.cpp
    src/remote/remote_screenshot.cpp
    src/remote/remote_session.cpp
    src/remote/remote_wire.cpp
    src/system/system.cpp
    src/system/stereo_slider.cpp
    src/text/builtin_font.cpp
    src/text/font_atlas.cpp
    src/text/font_texture.cpp
    src/text/layout.cpp
    src/text/utf8.cpp
    src/text/utf8_valid.cpp
    src/tilemap/map_animations.cpp
    src/tilemap/map_build.cpp
    src/tilemap/map_collision.cpp
    src/tilemap/map_collision_layers.cpp
    src/tilemap/map_copy.cpp
    src/tilemap/map_draw.cpp
    src/tilemap/map_filtered_grid.cpp
    src/tilemap/map_layout.cpp
    src/tilemap/map_load.cpp
    src/tilemap/map_load_layers.cpp
    src/tilemap/map_objects.cpp
    src/tilemap/map_properties.cpp
    src/tilemap/map_reload.cpp
    src/tilemap/map_property_table.cpp
    src/tilemap/map_runtime.cpp
    src/tilemap/map_strings.cpp
    src/tilemap/map_tiles.cpp
    src/tilemap/map_validate.cpp
    src/tilemap/map_validate_content.cpp
    src/tilemap/tile_animation.cpp
    src/tilemap/tilemap.cpp
    src/time/clock.cpp
    src/time/fixed_step.cpp
)
# Tweens and timers (spec 015): every float operation of the module lives in these files. No fused multiply-add,
# so the curves and the tweened values have the same bits on every compiler and system (plan 015 "Determinism").
set(_nnh_tween_sources
    src/tween/ease.cpp
    src/tween/ease_math.cpp
    src/tween/sequence_advance.cpp
    src/tween/sequence_build.cpp
    src/tween/sequence_steps.cpp
    src/tween/timer.cpp
    src/tween/tween_advance.cpp
    src/tween/tween_commands.cpp
    src/tween/tween_finish.cpp
    src/tween/tween_log.cpp
    src/tween/tween_scene.cpp
    src/tween/tween_set.cpp
    src/tween/tween_start.cpp
    src/tween/tween_update.cpp
    src/tween/tween_values.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_tween_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_tween_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Input actions (spec 017): every float comparison of the module lives in these files; no fused multiply-add, so the
# thresholds, dead zones and combined values are the same on every compiler and system (FR-22).
set(_nnh_actions_sources
    src/actions/action_combine.cpp
    src/actions/action_conflicts.cpp
    src/actions/action_contexts.cpp
    src/actions/action_debug.cpp
    src/actions/action_declare.cpp
    src/actions/action_edit.cpp
    src/actions/action_eval.cpp
    src/actions/action_events.cpp
    src/actions/action_hook.cpp
    src/actions/action_listen.cpp
    src/actions/action_queries.cpp
    src/actions/action_set.cpp
    src/actions/action_slots.cpp
    src/actions/bindings_apply.cpp
    src/actions/bindings_format.cpp
    src/actions/bindings_io.cpp
    src/actions/input_view.cpp
    src/actions/read_slots.cpp
    src/actions/source_eval.cpp
    src/actions/source_names.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_actions_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_actions_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Camera helpers (spec 018): every float operation of the rig lives in these files; no fused multiply-add, so the
# followed and shaken positions have the same bits on every compiler and on the 3DS (FR-12).
set(_nnh_camera_sources
    src/camera/camera_apply.cpp
    src/camera/camera_debug.cpp
    src/camera/camera_follow.cpp
    src/camera/camera_layout.cpp
    src/camera/camera_limits.cpp
    src/camera/camera_rig.cpp
    src/camera/camera_shake.cpp
    src/camera/camera_update.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_camera_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_camera_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Scene transitions (spec 023, D38): integer effect geometry and the frame timeline (spec 015's easings of an exact
# ratio); no fused multiply-add, so coverage and rectangles have the same bits on every compiler and on the 3DS. A
# game that never requests a transition links none of it; one that only calls draw_effect links only the geometry.
set(_nnh_transition_sources
    src/transition/effect_area.cpp
    src/transition/effect_fill.cpp
    src/transition/effect_iris.cpp
    src/transition/effect_query.cpp
    src/transition/transition_frame.cpp
    src/transition/transition_loading.cpp
    src/transition/transition_overlay.cpp
    src/transition/transition_queries.cpp
    src/transition/transition_request.cpp
    src/transition/transition_timeline.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_transition_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_transition_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Zoomed drawing (spec 018, D33): positions × zoom, then rounded; no fused multiply-add, so PC and 3DS put every
# zoomed draw on the same pixels.
set(_nnh_zoom_sources
    src/gfx/draw_list.cpp
    src/tilemap/tile_expand.cpp
    src/tilemap/tile_expand_zoom.cpp
    src/tilemap/visible_range.cpp
    src/tilemap/zoom_edges.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_zoom_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_zoom_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Collision layers and queries (spec 019, D34): exact decisions in double, results rounded once to float; no fused
# multiply-add, so PC and 3DS give the same hits bit for bit. Each file is linked only by a game that calls it.
set(_nnh_query_sources
    src/collision/box_cast.cpp
    src/collision/cells_crossed.cpp
    src/collision/exact.cpp
    src/collision/grid_walk.cpp
    src/collision/grid_walk_lattice.cpp
    src/collision/hit_list.cpp
    src/collision/layers.cpp
    src/collision/point_queries.cpp
    src/collision/query_check.cpp
    src/collision/ray_box.cpp
    src/collision/raycast_boxes.cpp
    src/collision/raycast_grid.cpp
    src/collision/raycast_world.cpp
)
# The queries' only square root: -fno-math-errno makes std::sqrt one instruction (no call into libm).
set(_nnh_query_sqrt_source src/collision/ray_distance.cpp)
target_sources(nnh_core_objects PRIVATE ${_nnh_query_sources} ${_nnh_query_sqrt_source})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_query_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
    set_source_files_properties(${_nnh_query_sqrt_source} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-math-errno")
endif()
# Pathfinding on grids (spec 025, D40): searches, fields, smoothing and footprints are integer-only; the float parts
# (cell <-> world, the follower) are built without fused multiply-add, so PC and 3DS give the same bits. Optional: a
# game that doesn't call it links none of it.
set(_nnh_pathfinding_sources
    src/pathfinding/field_build.cpp
    src/pathfinding/field_create.cpp
    src/pathfinding/field_query.cpp
    src/pathfinding/follower.cpp
    src/pathfinding/footprint.cpp
    src/pathfinding/map_create.cpp
    src/pathfinding/map_edit.cpp
    src/pathfinding/map_geometry.cpp
    src/pathfinding/map_sync.cpp
    src/pathfinding/open_heap.cpp
    src/pathfinding/path_check.cpp
    src/pathfinding/search_begin.cpp
    src/pathfinding/search_path.cpp
    src/pathfinding/search_step.cpp
    src/pathfinding/searcher_create.cpp
    src/pathfinding/smooth.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_pathfinding_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_pathfinding_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Object pools (spec 020, D35): integer-only; a game that includes <nnh/pool.hpp> links only what it calls.
set(_nnh_pool_sources
    src/pool/pool_core.cpp
    src/pool/pool_runtime.cpp
    src/pool/pool_scene.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_pool_sources})
# Entities, components and tags (spec 020, D35): integer-only, built on the pools' slot tables.
set(_nnh_entities_sources
    src/entities/block_layout.cpp
    src/entities/tags_find.cpp
    src/entities/world_components.cpp
    src/entities/world_create.cpp
    src/entities/world_destroy.cpp
    src/entities/world_flush.cpp
    src/entities/world_lifetime.cpp
    src/entities/world_module.cpp
    src/entities/world_reserve.cpp
    src/entities/world_reserve_many.cpp
    src/entities/world_scene.cpp
    src/entities/world_spawn.cpp
    src/entities/world_stats.cpp
    src/entities/world_tags.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_entities_sources})
# Prefabs (spec 021, D36): libraries of flattened prototypes spawned into worlds. Only prefab_map.cpp includes
# <nnh/tilemap.hpp>, so a game that spawns from code only links no tilemap code.
set(_nnh_prefabs_sources
    src/prefabs/library_add.cpp
    src/prefabs/library_create.cpp
    src/prefabs/library_find.cpp
    src/prefabs/library_layout.cpp
    src/prefabs/library_queries.cpp
    src/prefabs/prefab_flatten.cpp
    src/prefabs/prefab_map.cpp
    src/prefabs/prefab_spawn.cpp
    src/prefabs/prefab_tree_plan.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_prefabs_sources})
# Structured saves (spec 027, D45, D46): integer-only codec (floats move as bits), no allocation. Each file is linked
# only by a game that reaches it: a game without <nnh/saves.hpp> links none of them.
set(_nnh_saves_sources
    src/saves/old_fields.cpp
    src/saves/save_apply.cpp
    src/saves/save_convert.cpp
    src/saves/save_decode.cpp
    src/saves/save_dump.cpp
    src/saves/save_dump_env.cpp
    src/saves/save_encode.cpp
    src/saves/save_enum.cpp
    src/saves/save_file.cpp
    src/saves/save_header.cpp
    src/saves/save_migrate.cpp
    src/saves/save_report.cpp
    src/saves/save_rows.cpp
    src/saves/save_validate.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_saves_sources})
# Transforms (spec 022, D37): the shared deterministic sine and every float operation of the transform values. No fused
# multiply-add, so compositions, points, inverses and the sine have the same bits on every compiler and on the 3DS.
# A game that uses only <nnh/transform.hpp> links these objects and no entities code.
set(_nnh_transform_sources
    src/core/det_sine.cpp
    src/transform/affine.cpp
    src/transform/bounds.cpp
    src/transform/compose.cpp
    src/transform/relative.cpp
    src/transform/sin_cos.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_transform_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_transform_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Hierarchies (spec 022, D37): the engine's node component kind, links, the pass, world_now, walks, cascades. Every
# float operation shares the transforms' inline code, so the same rule: no fused multiply-add. gfx/draw_transform.cpp
# (a node's sprite) is in its own object: games that never draw a transform link none of it. prefabs/prefab_tree.cpp
# (prefab hierarchies) is reached only through nnh::child() and spawn_under(): prefabs without children link none of it.
set(_nnh_hierarchy_sources
    src/gfx/draw_transform.cpp
    src/prefabs/prefab_tree.cpp
    src/hierarchy/attach.cpp
    src/hierarchy/descendant_walk.cpp
    src/hierarchy/hierarchy_debug_draw.cpp
    src/hierarchy/hierarchy_queries.cpp
    src/hierarchy/node.cpp
    src/hierarchy/node_links.cpp
    src/hierarchy/node_removed.cpp
    src/hierarchy/propagate.cpp
    src/hierarchy/world_now.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_hierarchy_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_hierarchy_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Particles (spec 024, D39): emitters, their deterministic simulation and the draw expansion. Every float operation
# lives in these files, built without fused multiply-add, so PC and 3DS give the same particles bit for bit. Optional:
# a game that doesn't use emitters links none of it; gfx/particle_batches.cpp (the particle batches gfx reaches through
# an ops pointer) is linked only by games that draw or destroy emitters.
set(_nnh_particles_sources
    src/gfx/particle_batches.cpp
    src/particles/emitter_clock.cpp
    src/particles/emitter_create.cpp
    src/particles/emitter_draw.cpp
    src/particles/emitter_emit.cpp
    src/particles/emitter_queries.cpp
    src/particles/emitter_rate.cpp
    src/particles/emitter_scene.cpp
    src/particles/emitter_transform.cpp
    src/particles/emitter_update.cpp
    src/particles/particle_births.cpp
    src/particles/particle_derived.cpp
    src/particles/particle_desc_check.cpp
    src/particles/particle_expand.cpp
    src/particles/particle_shapes.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_particles_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_particles_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# 3D math (spec 026, D44): vectors, quaternions, matrices, projections. Only IEEE + - * /, a correctly rounded square
# root (-fno-math-errno: one instruction, no libm) and sin_cos, without fused multiply-add: the same bits on every
# compiler and on the 3DS. A game that doesn't use <nnh/math3d.hpp> links none of it.
set(_nnh_math3d_sources
    src/math3d/mat4.cpp
    src/math3d/mat4_inverse.cpp
    src/math3d/projection.cpp
    src/math3d/quat.cpp
    src/math3d/quat_basis.cpp
    src/math3d/quat_interp.cpp
    src/math3d/transform3d.cpp
    src/math3d/vec3.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_math3d_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_math3d_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-math-errno")
endif()
# Meshes (spec 026, D42): the .nnhmesh format, quantisation and validation (pure, also compiled into nnh-assetc so both
# write the same bytes), the mesh table and handles, code-built meshes, primitives and loading. Same float rules.
set(_nnh_mesh_sources
    src/mesh/create_mesh.cpp
    src/mesh/load_mesh.cpp
    src/mesh/make_quad.cpp
    src/mesh/mesh_reload.cpp
    src/mesh/mesh.cpp
    src/mesh/mesh_build.cpp
    src/mesh/mesh_layout.cpp
    src/mesh/mesh_measure.cpp
    src/mesh/mesh_quantize.cpp
    src/mesh/mesh_record.cpp
    src/mesh/mesh_table.cpp
    src/mesh/mesh_validate.cpp
    src/mesh/primitives.cpp
    src/mesh/region_uv.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_mesh_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_mesh_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-math-errno")
endif()
# 3D drawing (spec 026, D43): recording, culling, order, lights, the screen pass, queries. gfx/gfx3d_hook.cpp (the null
# hook pointer) is always linked; everything else only through the hook's registrar (gfx3d_ops.cpp, plan P14).
set(_nnh_gfx3d_sources
    src/gfx/gfx3d_hook.cpp
    src/gfx/stereo_shift.cpp
    src/gfx/world_split.cpp
    src/gfx3d/background.cpp
    src/gfx3d/billboard_batch.cpp
    src/gfx3d/billboard_geometry.cpp
    src/gfx3d/billboard_record.cpp
    src/gfx3d/billboard_reserve.cpp
    src/gfx3d/billboard_write.cpp
    src/gfx3d/camera3d.cpp
    src/gfx3d/comfort.cpp
    src/gfx3d/cull.cpp
    src/gfx3d/debug_draw3d.cpp
    src/gfx3d/draw_options_check.cpp
    src/gfx3d/eye_setup.cpp
    src/gfx3d/fades.cpp
    src/gfx3d/fog.cpp
    src/gfx3d/gfx3d_init.cpp
    src/gfx3d/gfx3d_ops.cpp
    src/gfx3d/layer_depth.cpp
    src/gfx3d/lighting.cpp
    src/gfx3d/material_check.cpp
    src/gfx3d/order.cpp
    src/gfx3d/pass_draws.cpp
    src/gfx3d/probe.cpp
    src/gfx3d/record.cpp
    src/gfx3d/screen_pass.cpp
    src/gfx3d/screen_project.cpp
    src/gfx3d/stats3d.cpp
    src/gfx3d/stereo_math.cpp
    src/gfx3d/stereo_readout.cpp
    src/gfx3d/stereo_readout_state.cpp
    src/gfx3d/submit3d.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_gfx3d_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_gfx3d_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-math-errno")
endif()
# UI widgets (spec 028, D48): a retained widget tree in one block, integer layout, focus, input through a UI input
# value, drawing through public gfx calls. Optional: a game that doesn't include <nnh/ui.hpp> links none of it; the
# prompt (ui_prompt.cpp), the actions adapter (ui_actions.cpp) and the bus events (ui_events.cpp) are linked only by
# games that call them. No fused multiply-add: the cursor's one eased value and the float → integer conversions round
# the same everywhere.
set(_nnh_ui_sources
    src/ui/ui_actions.cpp
    src/ui/ui_anchor.cpp
    src/ui/ui_box_math.cpp
    src/ui/ui_create.cpp
    src/ui/ui_cursor.cpp
    src/ui/ui_debug.cpp
    src/ui/ui_desc_check.cpp
    src/ui/ui_draw.cpp
    src/ui/ui_draw_list.cpp
    src/ui/ui_draw_out.cpp
    src/ui/ui_draw_widgets.cpp
    src/ui/ui_events.cpp
    src/ui/ui_focus.cpp
    src/ui/ui_fonts.cpp
    src/ui/ui_geometric.cpp
    src/ui/ui_input_raw.cpp
    src/ui/ui_layout.cpp
    src/ui/ui_layout_arrange.cpp
    src/ui/ui_layout_measure.cpp
    src/ui/ui_list.cpp
    src/ui/ui_modal.cpp
    src/ui/ui_navigate.cpp
    src/ui/ui_nine_slice.cpp
    src/ui/ui_number.cpp
    src/ui/ui_parts.cpp
    src/ui/ui_prompt.cpp
    src/ui/ui_queries.cpp
    src/ui/ui_release.cpp
    src/ui/ui_repeat.cpp
    src/ui/ui_results.cpp
    src/ui/ui_reveal.cpp
    src/ui/ui_reveal_chars.cpp
    src/ui/ui_scene.cpp
    src/ui/ui_scroll_box.cpp
    src/ui/ui_setters.cpp
    src/ui/ui_style.cpp
    src/ui/ui_text_seam.cpp
    src/ui/ui_text_source.cpp
    src/ui/ui_touch.cpp
    src/ui/ui_tree.cpp
    src/ui/ui_update.cpp
    src/ui/ui_values.cpp
    src/ui/ui_widget_new.cpp
    src/ui/ui_widgets_boxes.cpp
    src/ui/ui_widgets_display.cpp
    src/ui/ui_widgets_input.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_ui_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_ui_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Game fonts and localization (spec 029, D49, D50): integer-only. The system language (system::language(), the remote's
# override, tag rules) is linked only by games that ask for it (localization does) and by the Debug/Development remote.
set(_nnh_language_sources
    src/system/language_override.cpp
    src/system/language_tag.cpp
    src/system/system_language.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_language_sources})
# Shared text code (D49): line-break classes, faces, runs, the one wrapper (spec 028's labels and draw_text), measuring,
# drawing with game fonts. break_class.cpp is pure (also in nnh-assetc).
set(_nnh_text_sources
    src/text/break_class.cpp
    src/text/font_metrics.cpp
    src/text/font_resolve.cpp
    src/text/text_draw.cpp
    src/text/text_measure.cpp
    src/text/text_missing.cpp
    src/text/text_face.cpp
    src/text/text_wrap.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_text_sources})
# Dialogue lines and cutscene presentation (spec 036, D62): the queue (timing, text ring, frame step, voice, scene
# binding), the cinematic mode and the ready subtitle, each in its own files so a game links only what it calls.
set(_nnh_dialogue_sources
    src/dialogue/cinematic.cpp
    src/dialogue/cinematic_bars.cpp
    src/dialogue/cinematic_scene.cpp
    src/dialogue/line_timing.cpp
    src/dialogue/queue.cpp
    src/dialogue/queue_scene.cpp
    src/dialogue/queue_update.cpp
    src/dialogue/queue_voice.cpp
    src/dialogue/subtitle.cpp
    src/dialogue/text_ring.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_dialogue_sources})
# Cheap static 2D (spec 039, D68, D69): textures made and changed in code, and the text cache (pure packing, line strips
# and composition; entries, drawing, following languages and fonts, the scene binding). Reached only through
# create_texture/update_texture and TextCache: a game that uses neither links neither.
set(_nnh_texture_pixels_sources
    src/gfx/texture_pixels.cpp
)
set(_nnh_text_cache_sources
    src/text/text_epoch.cpp
    src/text_cache/cache_compose.cpp
    src/text_cache/cache_create.cpp
    src/text_cache/cache_draw.cpp
    src/text_cache/cache_entries.cpp
    src/text_cache/cache_follow.cpp
    src/text_cache/cache_scene.cpp
    src/text_cache/capacity.cpp
    src/text_cache/compose.cpp
    src/text_cache/span_alloc.cpp
    src/text_cache/strip_packer.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_texture_pixels_sources} ${_nnh_text_cache_sources})
# Game fonts (spec 029, D49): the .nnhfont format and validator (pure, shared with nnh-assetc), the page codec, the font
# table, loading, lookups. Reached only through load_font() (it sets gfx's resolver): a game that never loads a font
# links none of it.
set(_nnh_font_sources
    src/font/font.cpp
    src/font/font_debug.cpp
    src/font/font_format.cpp
    src/font/font_index.cpp
    src/font/font_load.cpp
    src/font/font_reload.cpp
    src/font/font_table.cpp
    src/font/font_validate.cpp
    src/font/page_codec.cpp
    src/gfx/texture_alpha.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_font_sources})
# Localization (spec 029, D50): the converted formats' validator and the plural interpreter (pure, shared with
# nnh-assetc), the module state, lookups, format, switching; fonts per language and the UI's adapter in their own files.
# Reached only through loc:: calls: a game that never calls them links none of it.
set(_nnh_loc_sources
    src/loc/loc_debug.cpp
    src/loc/loc_fonts.cpp
    src/loc/loc_format.cpp
    src/loc/loc_lookup.cpp
    src/loc/loc_number.cpp
    src/loc/loc_reload.cpp
    src/loc/loc_queries.cpp
    src/loc/loc_state.cpp
    src/loc/loc_switch.cpp
    src/loc/loc_ui.cpp
    src/loc/loc_validate.cpp
    src/loc/plural.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_loc_sources})
# Live values (spec 030, D51): names, stepping, the value text (Ryu's f2s, third_party/ryu) and the wire's live messages
# are pure and shared with the `nnh` tool. Stepping has no fused multiply-add, so the panel, `nnh` and every system step
# to the same bits. The module is reached only through live:: calls (and the remote decoder, Debug/Development): a game
# that never calls them links none of it; Release links none of it.
set(_nnh_live_pure_sources
    src/live/live_format.cpp
    src/live/live_names.cpp
    src/remote/live_wire.cpp
)
set(_nnh_live_steps_source src/live/live_steps.cpp)
# The module: the registry block, tunables, the application point, watches, the dump, the ops table core reaches it by
# (debug/live_hook.cpp holds the pointer: Debug/Development branches only).
set(_nnh_live_sources
    src/debug/live_hook.cpp
    src/live/live_apply.cpp
    src/live/live_control.cpp
    src/live/live_dump.cpp
    src/live/live_ops.cpp
    src/live/live_panel_draw.cpp
    src/live/live_panel_model.cpp
    src/live/live_panel_touch.cpp
    src/live/live_remote.cpp
    src/live/live_registry.cpp
    src/live/live_reload.cpp
    src/live/live_tune.cpp
    src/live/live_watch.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_live_pure_sources} ${_nnh_live_steps_source} ${_nnh_live_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_live_steps_source} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# Hot reload of assets (spec 031, D53, D54): the wire, the receiver and names are pure and shared with the `nnh` tool.
# Reached only from Debug/Development branches (the remote session, the apply point): Release links none of it.
set(_nnh_reload_pure_sources
    src/reload/reload_names.cpp
    src/reload/reload_overlay.cpp
    src/reload/reload_receiver.cpp
    src/reload/reload_wire.cpp
)
# The game side: received files, reads through the overlay, the batch engine, the apply point, the session's glue.
set(_nnh_reload_sources
    src/reload/reload_apply.cpp
    src/reload/reload_assets.cpp
    src/reload/reload_batch.cpp
    src/reload/reload_files.cpp
    src/reload/reload_hooks.cpp
    src/reload/reload_index.cpp
    src/remote/remote_reload.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_reload_pure_sources} ${_nnh_reload_sources})
# The deterministic game-logic kit (spec 037, D58, D59). Its headers are inline; these are the blends that need other
# headers (no fused multiply-add: the same bits everywhere), the float mode's public scope over the contract, and the
# subnormal watch (reached only from Debug/Development branches). A game that uses none of it links none of it.
set(_nnh_logic_sources
    src/logic/blend3d.cpp
    src/logic/blend_values.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_logic_sources} src/floats/float_scope.cpp src/floats/subnormal_watch.cpp)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_logic_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-math-errno")
endif()
# 3D motion and collision (spec 042, D72, D73): curves moved along by distance, the cursor, the tests between 3D shapes,
# and the Quat tween's rules (reached only through tween_use_quat(), so a game that tweens no Quat links no 3D math).
# Only IEEE + - * /, correctly rounded square roots (-fno-math-errno: one instruction, no libm), no fused multiply-add:
# the same bits on every compiler and on the 3DS. A game that uses none of it links none of it.
set(_nnh_motion3d_sources
    src/collision3d/casts3d.cpp
    src/collision3d/overlaps3d.cpp
    src/collision3d/raycast3d.cpp
    src/collision3d/sphere_view.cpp
    src/curve/curve_create.cpp
    src/curve/curve_cursor.cpp
    src/curve/curve_locate.cpp
    src/curve/curve_nearest.cpp
    src/curve/curve_queries.cpp
    src/curve/curve_segment.cpp
    src/tween/tween_quat.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_motion3d_sources})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${_nnh_motion3d_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-math-errno")
endif()
# Measuring a frame (spec 038, D70, D71). The meter's arithmetic and its lines work in every build and are linked only
# when called; the stamps, the parts and the new count are reached from Debug/Development branches of app.cpp only.
set(_nnh_measure_sources
    src/measure/busy.cpp
    src/measure/frame_meter.cpp
    src/measure/frame_page.cpp
    src/measure/frame_parts.cpp
    src/measure/frame_stamps.cpp
    src/measure/headroom_line.cpp
    src/measure/headroom_run.cpp
    src/measure/headroom_search.cpp
    src/measure/meter_line.cpp
    src/measure/new_count.cpp
    src/measure/slot_rule.cpp
    src/remote/probe_wire.cpp
    src/remote/remote_probe.cpp
)
target_sources(nnh_core_objects PRIVATE ${_nnh_measure_sources})
target_include_directories(nnh_core_objects PUBLIC include PRIVATE src)
# FR-3 (spec 034): what CMake read from <nnh/version.hpp>, on version_check.cpp only (a version bump recompiles it alone).
target_sources(nnh_core_objects PRIVATE src/core/version_check.cpp)
set_source_files_properties(src/core/version_check.cpp TARGET_DIRECTORY nnh_core_objects PROPERTIES COMPILE_DEFINITIONS
    "NNH_CMAKE_VERSION_MAJOR=${NNHGE_VERSION_MAJOR};NNH_CMAKE_VERSION_MINOR=${NNHGE_VERSION_MINOR};NNH_CMAKE_VERSION_PATCH=${NNHGE_VERSION_PATCH};NNH_CMAKE_VERSION_STRING=\"${NNHGE_VERSION_STRING}\"")
# stb_vorbis (third_party/stb_vorbis/README.md): compiled once from src/audio/stb_vorbis_unit.c (ours: it includes the
# unmodified vendored stb_vorbis.c through the include path and adds a push-data rewind), push-data API only, warnings
# off as third-party C.
add_library(nnh_stb_vorbis OBJECT src/audio/stb_vorbis_unit.c)
target_include_directories(nnh_stb_vorbis PRIVATE ${PROJECT_SOURCE_DIR}/third_party/stb_vorbis)
target_compile_definitions(nnh_stb_vorbis PRIVATE STB_VORBIS_NO_PULLDATA_API)
if(MSVC)
    target_compile_options(nnh_stb_vorbis PRIVATE /w)
else()
    target_compile_options(nnh_stb_vorbis PRIVATE -w)
    # Sanitizer builds (Linux checks): stb_vorbis builds Ogg CRCs with `byte << 24` on int, which UBSan
    # reports as shift-base; the result is right on every compiler we use. Every other check stays on.
    if(CMAKE_C_FLAGS MATCHES "sanitize=[^ ]*undefined")
        target_compile_options(nnh_stb_vorbis PRIVATE -fno-sanitize=shift-base)
    endif()
endif()
target_link_libraries(nnh_core_objects PRIVATE nnh::core_contract nnh_stb_vorbis nnh_ryu)
target_include_directories(nnh_core_objects PRIVATE ${PROJECT_SOURCE_DIR}/third_party/stb_vorbis)
nnh_engine_options(nnh_core_objects)

# Build flavor (docs/architecture/foundation.md#build-flavors), PUBLIC so games and platform
# libraries see the same value through <nnh/build.hpp>:
#   Debug -> Debug, RelWithDebInfo -> Development, Release/MinSizeRel -> Release.
set(_nnh_flavor_definitions
    $<$<CONFIG:Debug>:NNH_FLAVOR_DEBUG>
    $<$<CONFIG:RelWithDebInfo>:NNH_FLAVOR_DEVELOPMENT>
    $<$<CONFIG:Release,MinSizeRel>:NNH_FLAVOR_RELEASE>)
target_compile_definitions(nnh_core_objects PUBLIC ${_nnh_flavor_definitions})
target_compile_definitions(nnh_core_contract INTERFACE ${_nnh_flavor_definitions})

# The opt-in operator new count (spec 038 FR-12, D71): nnh_add_game(... COUNT_NEW) links this object library, whose one
# file replaces the global operator new/delete in Debug and Development (empty in Release).
add_library(nnh_count_new OBJECT src/measure/count_new_hook.cpp)
add_library(nnh::count_new ALIAS nnh_count_new)
target_include_directories(nnh_count_new PRIVATE src)
target_link_libraries(nnh_count_new PRIVATE nnh::core_contract)
nnh_engine_options(nnh_count_new)

# The static library nnh_core (alias nnh::core) in engine/core/libnnh_core.a, as before the split.
set(_nnh_core_binary_dir "${CMAKE_CURRENT_BINARY_DIR}")
set(_nnh_core_include_dir "${CMAKE_CURRENT_SOURCE_DIR}/include")
add_subdirectory(archive)
