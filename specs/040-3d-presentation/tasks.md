# Tasks 040: 3D presentation: billboards, overlays, fades and blend modes

Status: approved 2026-12-07 (with plan.md, under the maintainer's delegation); part A implemented, reviewed (again 2026-12-08) and checked on Linux (stages 0–7, 2026-12-07); **console checks passed** (stage 8, 2026-12-08: T8.1, T8.2; AC-10's targets not all met, the measured numbers accepted as budgets by the maintainer, 2026-12-09; T8.3's look approved 2026-12-10; the spikes T8.4–T8.5 passed 2026-12-11: fog W-buffer, grey mask 0x4); **part B implemented, console and Linux checks passed** (2026-12-11: fog by the fog unit with a shared 128-entry table in a W-buffer pass, saturation by combiner stages 3-5 with mask `0x4`; [reviewed](../../docs/reviews/2026-12-11-spec-040-part-b.md); `fog_grey.nnhs`, `presentation.nnhs` and `presentation_bench.nnhs` PASS on the Old 3DS XL, fog on a full screen +0.03 ms (AC-10 met), costs in gfx3d.md; Linux: GCC 14, 32-bit and ASan unit runs clean)
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/040-3d-presentation`. While developing, run the
module's tests (`nnh_tests make_quad billboard_ draw_groups fades background presentation_ draw_options raster`); the
full suite at stage ends. Deviations found while building go into plan.md as "Stage N refinements".

**Part A** = stages 0–7 (built now, on the PC, the Linux VM and in the 3DS code). **Stage 8** = the console checks
of part A, with the part B spikes (pending: the maintainer only presses Y). **Stage 9** = part B (fog, saturation),
built after stage 8.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; every earlier golden unchanged (the models self-check `A3BF4EDF` and stereo `B3550D40`, the raster golden
tests, `dialogue` `30B775F9`, `audio` speech `2611094F`, `determinism` `56A3FAFD`, `particles: PASS C5EF1A84`,
`camera: PASS 5201E6CF`, `queries: PASS 4ACAA177`, `prefabs: PASS 7BB7901E`, `hierarchy: PASS 23DB5C36`,
`pathfinding: PASS 1C0B5992`, `transitions: PASS BFE1D810`, `ui: PASS 30400DA6`, `live` `7A849F13`, localization
`21809981`, the saves goldens, the platformer replay ctest); `python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; `examples/models` check and stereo lines; the 3DS `models` `.text` size (3ds-release); showcase screenshots
  kept as `build/logs/040-models-before.png` — covers FR-14

## Stage 1 — options, groups and the order (pure)

- [x] **T1.1** `DrawGroup3D`, the `DrawOptions3D` members (group, `near_fade`, `fade_start`, `fade_end`), their
  checks — files: `include/nnh/gfx3d.hpp`, `src/gfx3d/draw_options_check.hpp`, `draw_options_check.cpp`,
  `record.cpp`, `gfx3d_state.hpp`, `tests/gfx3d/test_draw_options_check.cpp` — test: `negative_near_fade_asserts`,
  `fade_end_not_past_start_asserts`, `non_finite_fade_asserts`, `background_with_fade_asserts`, each with no record
  — covers FR-15 (AC-12)
- [x] **T1.2** Groups in the order — files: `src/gfx3d/order.cpp`, `pass3d.hpp`, `tests/gfx3d/test_draw_groups.cpp`
  — test: `order_without_groups_is_todays` (random lists, bit for bit), `background_first_in_call_order`,
  `overlays_last_in_call_order_after_blended` — covers FR-7, FR-12, FR-14
- [x] **T1.3** `[P]` Fades, pure — files: `src/gfx3d/fades.hpp`, `fades.cpp`, `tests/gfx3d/test_fades.cpp` — test:
  `near_pair_zero_at_near_one_at_end`, `far_pair_one_at_start_zero_at_end`, `off_pair_is_0_1`,
  `bite_near_when_sphere_reaches_range`, `no_bite_when_sphere_beyond` — covers FR-9, FR-10
- [x] **T1.4** `[P]` The background's view, pure — files: `src/gfx3d/background.cpp`, `pass3d.hpp`,
  `tests/gfx3d/test_background.cpp` — test: `rotation_only_view_ignores_position`,
  `scaled_sphere_inside_planes_radius_1_and_10000`, `scaled_picture_unchanged` (to_screen of scaled points equal
  within an ulp), `eyes_differ_by_parallax_of_infinity` — covers FR-12 (AC-7)

## Stage 2 — additive, depth state and fades through the backends

- [x] **T2.1** `AlphaMode::Add`, `Material3DGpu::alpha` 3, `Draw3D::depth` and `fade` in the contract;
  `material_check` — files: `include/nnh/mesh.hpp`, `contract/nnh/platform/video3d.hpp`,
  `src/gfx3d/material_check.cpp`, `submit3d.cpp`, `tests/gfx3d/test_record.cpp` — test: `add_is_a_valid_alpha_mode`,
  `make_draw_fills_depth_and_fade`, `fade_on_opaque_forces_blend_state` — covers FR-6, FR-9, FR-10
- [x] **T2.2** The rasteriser: additive, depth mode 1, the fade attribute — files:
  `engine/platforms/shared/raster3d/raster3d.hpp`, `vertex_stage.cpp`, `shade.cpp`, `raster3d.cpp`,
  `tests/raster3d/test_raster.cpp` — test: `additive_adds_and_clamps`, `depth_mode_1_neither_tests_nor_writes`,
  `fade_factor_per_vertex_interpolated`, `fade_off_same_bytes` (the existing goldens) — covers FR-6, FR-7, FR-9,
  FR-10, FR-14
- [x] **T2.3** The pass: groups, depth state, fades, background view, `submissions`; the draw loop moved to
  `pass_draws.cpp` — files: `src/gfx3d/screen_pass.cpp`, `pass_draws.cpp`, `stats3d.cpp`, core `CMakeLists.txt`,
  `tests/gfx3d/test_screen_pass.cpp`, `test_screen_pass_stereo.cpp` — test: `background_draw_depth_1_rotation_view`,
  `overlay_depth_1_last`, `opaque_with_biting_fade_in_blended_group`, `submissions_one_per_submesh`, the existing
  pass tests unchanged — covers FR-7, FR-9, FR-10, FR-12, FR-14
- [x] **T2.4** Pixel tests on the fake platform — files: `tests/gfx3d/test_presentation_pixels.cpp` — test:
  `additive_red_over_blue_is_magenta_either_order`, `blended_red_over_blue_is_red`,
  `overlay_marker_inside_sphere_visible`, `marker_without_overlay_hidden`, `later_overlay_on_top_whichever_nearer`,
  `overlay_stereo_eyes_differ_by_depth_parallax`, `streak_invisible_past_fade_end`,
  `plane_through_near_range_clear_near_solid_far`, `object_beyond_small_background_drawn_over_it` — covers FR-6,
  FR-7, FR-9, FR-10, FR-12 (AC-3, AC-4, AC-5, AC-7)
- [x] **T2.5** The 3DS backend: the shader's `fade` uniform, additive blend, depth state 1 in the pass cache, the
  constants run of 12 floats — files: `engine/platforms/3ds/shaders/mesh3d.v.pica`, `src/video3d_3ds.hpp`,
  `video3d_3ds.cpp`, `pass3d_3ds.cpp`, `pass_cache3d.hpp` — test: `3ds-release` and `3ds-dev` build clean; the clean
  build budget; the console probes in stage 8 — covers FR-6, FR-7, FR-9, FR-10, FR-12, FR-13

## Stage 3 — `make_quad` and the facing helper

- [x] **T3.1** `QuadDesc`, `make_quad` — files: `include/nnh/mesh.hpp`, `src/mesh/make_quad.cpp`, core
  `CMakeLists.txt`, `tests/mesh/test_make_quad.cpp` — test: `quad_two_triangles_normals_plus_z`,
  `quad_region_uv_over_texture_size`, `quad_pivot_at_origin`, `bad_size_refused`, `one_sided_culled_from_behind`,
  `two_sided_drawn_from_behind` (fake pixels) — covers FR-1 (AC-1)
- [x] **T3.2** `[P]` Billboard geometry and `facing_rotation`, pure — files: `include/nnh/gfx3d.hpp`,
  `src/gfx3d/billboard_geometry.hpp`, `billboard_geometry.cpp`, `tests/gfx3d/test_billboard_geometry.cpp` — test:
  `screen_facing_normal_is_view_axis` (a set of rotations), `axis_facing_keeps_axis`, `axis_parallel_to_view_falls_back`,
  `rotation_and_pivot_move_corners`, `pixel_size_16_at_three_distances` (perspective, orthographic),
  `pixel_size_keeps_position_depth`, `per_eye_center_equals_point`, `facing_rotation_matches_corners` — covers FR-3,
  FR-4 (AC-1)

## Stage 4 — billboards and batches

- [x] **T4.1** The dynamic mesh in the contract, pc and fake — files: `contract/nnh/platform/video3d.hpp`,
  `engine/platforms/pc/src/video3d_pc.cpp`, `engine/platforms/fake/src/video3d_fake.cpp`,
  `fake/include/nnh/platform_fake.hpp`, `tests/platform_conformance/` (the 3D contract cases) — test:
  `dynamic_mesh_written_vertices_drawn`, `dynamic_mesh_destroyed_frees` — covers FR-5
- [x] **T4.2** `reserve_billboards`, `draw_billboard` — files: `src/gfx3d/billboard_record.cpp`, `gfx3d_state.hpp`,
  `gfx3d_init.cpp`, `stats3d.cpp`, core `CMakeLists.txt`, `tests/gfx3d/test_billboard_record.cpp` — test:
  `without_reservation_asserts`, `reserve_with_3d_off_unsupported`, `record_carries_region_tint_rotation_pivot`,
  `outside_view_counted_culled`, `past_max_draws_dropped`, `past_reservation_dropped`, `negative_size_asserts`,
  `zero_axis_asserts`, `reserve_0_frees` — covers FR-2, FR-15 (AC-1, AC-12)
- [x] **T4.3** Batches — files: `src/gfx3d/billboard_batch.hpp`, `billboard_batch.cpp`, `screen_pass.cpp`,
  `pass_draws.cpp`, `tests/gfx3d/test_billboard_batch.cpp` — test: `sixteen_same_material_one_submission`,
  `sixteen_alternating_sixteen_submissions`, `group_or_fade_change_breaks_run`, `blended_run_written_back_to_front`,
  `quantised_corners_within_a_step`, `parity_alternates_meshes` — covers FR-5 (AC-2)
- [x] **T4.4** Billboard pixels — files: `tests/gfx3d/test_presentation_pixels.cpp` — test:
  `billboard_faces_camera_pixels`, `pixel_sized_billboard_16px_wide`, `overlay_billboard_reticle_over_sphere`,
  `additive_billboards_add` — covers FR-2 – FR-7
- [x] **T4.5** The 3DS dynamic mesh — files: `engine/platforms/3ds/src/mesh_dynamic_3ds.cpp`, `video3d_3ds.cpp`,
  platform `CMakeLists.txt` — test: 3DS builds clean; the console's `billboards` page in stage 8 — covers FR-5,
  FR-13
- [x] **T4.6** Allocation over a frame with every option — files: `tests/gfx3d/test_presentation_pixels.cpp` — test:
  `frame_with_every_option_allocates_nothing` (the tests' allocation counter) — covers FR-15 (AC-12)

## Stage 5 — the example page and benches

- [x] **T5.1** `examples/models` presentation page: billboards (screen, axis, pixel-sized), additive glows over a
  bright plane, an overlay reticle inside a sphere, a faded streak field, a near pass of a subdivided plane, a
  background sphere — files: `examples/models/presentation_scene.hpp`, `presentation_scene.cpp`, `main.cpp`,
  `CMakeLists.txt` — test: `MODELS_SHOT=billboards|additive|overlay|nearfade|sky` screenshots read back — covers
  AC-9 (part A pages)
- [x] **T5.2** Probes and the script — files: `examples/models/presentation_probes.cpp`, `tests/presentation.nnhs`,
  `tests/golden.txt` — test: `nnh run models --pc --script examples/models/tests/presentation.nnhs` PASS; the check
  and stereo scripts still `A3BF4EDF`, `B3550D40` — covers FR-13, FR-14 (AC-8)
- [x] **T5.3** `[P]` Bench cases — files: `examples/models/bench_scene.cpp`, `tests/bench.nnhs` — test: the cases
  run and print (64 billboards one texture; 64 separate quads; a full-screen additive quad; the background sphere and
  the same sphere drawn normally; the presentation page), verdicts judged in Development — covers FR-16 (AC-10 setup)

## Stage 6 — docs

- [x] **T6.1** `docs/api/gfx3d.md` (billboards, groups, fades, additive, stats' `submissions`, how the options
  combine, tolerance, Costs placeholders naming the bench cases), `docs/api/mesh.md` (`make_quad`, `Add`),
  `docs/guides/models.md` (a reticle, a halo, a sky, fades; subdivide for the near fade), `docs/architecture/rendering.md`
  (groups, dynamic meshes), header comments — covers AC-11, VIII
- [x] **T6.2** `CHANGELOG.md` (`### Experimental`), `docs/api/stability.md` (the additions experimental, no stable
  header), `docs/ROADMAP.md` and `specs/README.md` ("part A implemented, console checks pending"), `CLAUDE.md`'s
  feature paragraph, this file and plan.md's results — covers VIII, XII

## Stage 7 — review and Linux

- [x] **T7.1** One independent review (`nnh-reviewer`) and the `final` Linux pass (`scripts/vm_check.sh final`)
  together; fixes re-checked with `fast` — files: `docs/reviews/2026-12-07-spec-040.md`, plan.md — covers all
- [x] **T7.2** A second independent review (2026-12-08) with manual mutations of the key lines — files:
  `docs/reviews/2026-12-07-spec-040.md` ("Second review"), `tests/gfx3d/test_billboard_batch.cpp`,
  `tests/gfx3d/gfx3d_fixture.hpp` — covers FR-5

## Stage 8 — console checks (T8.1 and T8.2 done 2026-12-08, T8.3 2026-12-10, T8.4–T8.5 2026-12-11)

- [x] **T8.1** `nnh run models --script examples/models/tests/presentation.nnhs` on the Old 3DS XL, mono and stereo:
  the part A probes within the tolerances (additive ±3, faded ±6, the rest as spec 026), the maintainer's yes/no on
  each page (AC-8, AC-9) — done 2026-12-08: `presentation: PASS 02D1A0A8`, probes PASS mono and stereo, PNGs per page
  (the yes/no answers are the maintainer's)
- [x] **T8.2** `tests/presentation_bench.nnhs`: the part A costs into `gfx3d.md` "Costs" with case and date (AC-10,
  FR-16); and spec 026's `tests/bench.nnhs` again (the shader's seven fade instructions per vertex: its budgets must
  still hold; review S5) — done 2026-12-08: the costs are in `gfx3d.md` "Costs" (the pages miss 23/600 slots mono
  and 81/600 stereo: accepted as budgets by the maintainer, 2026-12-09); spec 026's `bench.nnhs` PASS with the fade
- [x] **T8.3** Spike Q4: the `nearfade` page's look (a concave mesh, a plane) — keep the blended switch or plan the
  dither fallback — done 2026-12-10 on the Old 3DS XL (a Development build of main 537bc10b): the look is good, so the
  blended switch stays and no dither fallback is planned
- [x] **T8.4** Spike Q3 (`presentation.nnhs`, `fog-spike` section, a backend test build): the fog unit with the
  shared table in W-buffer mode, probes at three distances within ±8 — pick the fog path — done 2026-12-11 on the Old
  3DS XL (a Development build of branch `spike/040-fog-grey`, `spikes.nnhs`, `spikes: verdict PASS fog=PASS
  grey=PASS`): every W-buffer probe within 1 of the expected colour (red 230,50,50; green 114,199,139; blue
  190,200,220; white 228,229,232 in both draw orders; magenta 198,149,212); the Z-buffer diagnostic reads the fog colour
  at every probe, as derived. Path: D65's fog unit with the shared table and the W-buffer pass (T9.1/T9.2 as planned)
- [x] **T8.5** Spike Q5 (`grey-spike` section): combiner stages 3–5 on a lit textured draw, probes within ±8 —
  pick the saturation path — done 2026-12-11, the same run: grey 255 gives the lit colour back exactly with mask `0x4`
  (the first mask tried); grey 0 and 128 within 2 of the plan's reference and within 1 of the printed combiner model
  (e.g. 67,67,68 vs 66; 176,142,102 vs 175,141,102). Path: the three combiner stages with mask `0x4` for T9.3

## Stage 9 — part B (built 2026-12-11; console and Linux checks passed the same day)

- [x] **T9.1** `Fog3D`, `set_fog`, `Material3D::fog`, the shared table — files: `include/nnh/gfx3d.hpp`,
  `mesh.hpp`, `src/gfx3d/fog.cpp`, `engine/platforms/shared/raster3d/fog_table.hpp/.cpp`,
  `tests/gfx3d/test_fog_table.cpp` — test: `table_linear_start_end`, `fog_end_before_start_asserts`,
  `fog_keeps_opaque_in_opaque_group` — covers FR-8, FR-15 — done: also `fog_table_reads_the_console_spike_probes_within_one`,
  `fog_table_rebuilds_only_for_a_new_range`, `fog_and_saturation_default_off`
- [x] **T9.2** Fog in the rasteriser and the 3DS (the path stage 8 picked) — test: pixels at three distances, a
  material that opts out, background never fogged (AC-5 fog half) — covers FR-8, FR-13 — done:
  `tests/gfx3d/test_fog_pixels.cpp` (five tests); the 3DS in `engine/platforms/3ds/src/fog_grey_3ds.cpp`
- [x] **T9.3** `set_saturation`, `DrawOptions3D::saturation`, the rasteriser and the 3DS combiners — test:
  `blue_at_0_is_its_grey`, `at_1_unchanged`, `screen_0_draw_override_1_keeps_colour` (AC-6) — covers FR-11, FR-13
  — done: `tests/gfx3d/test_saturation_pixels.cpp` (six tests), `draw_saturation_out_of_range_asserts`,
  `saturation_resolved_per_draw_with_screen_default`, `billboards_of_another_saturation_or_fog_split_a_batch`
- [x] **T9.4** Example pages `fog` and `grey`, bench cases (fog full screen, saturation on every draw), docs, a
  console run — covers FR-16, AC-8 – AC-11 — done on the PC: pages `fog` and `grey`
  (`presentation_fog_grey.cpp`), their probes in the presentation check (eight each, the floor and the screen's
  saturation included after the review), four bench cases, the console script `tests/fog_grey.nnhs` (PASS in the
  simulator), golden hashes for both pages; [reviewed](../../docs/reviews/2026-12-11-spec-040-part-b.md)
- [x] **T9.5** The console run on the Old 3DS XL: `nnh run models --script examples/models/tests/fog_grey.nnhs`,
  `presentation.nnhs` and `presentation_bench.nnhs` (its part B numbers into `gfx3d.md` "Costs"), the maintainer's
  yes/no on the fog and grey pictures — covers AC-5, AC-6, AC-10, AC-11 — done 2026-12-11 (Development build of
  `feat/040-part-b`): `fog_grey.nnhs` PASS (probes fog and grey PASS; the pictures: the fog melts without bands, the
  marker stays yellow, the world grey with the ship in colour, the right eye right), `presentation.nnhs` PASS mono
  and stereo (`02D1A0A8`, part A unchanged), `presentation_bench.nnhs` PASS: fog on a full screen +0.004 ms mono,
  +0.03 ms stereo, no GPU time (AC-10 met); each page alone at 60 Hz, the GPU at most 5.7 ms; misses only when the
  whole scene swaps every frame (an open note, not a budget miss); numbers in `gfx3d.md` "Costs"
