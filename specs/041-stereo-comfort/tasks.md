# Tasks 041: Stereo comfort and depth for 2D

Status: approved 2026-12-08 (with plan.md, under the maintainer's delegation); **part A implemented, console and Linux checks passed** (stages 0–7, 2026-12-08; deviations in plan.md "Stage refinements"; [reviewed](../../docs/reviews/2026-12-08-spec-041.md) and checked on Linux the same day); stage 8 done on the Old 3DS XL 2026-12-08/09, T8.2's six answers yes 2026-12-10; AC-9's readout cost over its target, the measured numbers accepted as budgets by the maintainer, 2026-12-09
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/041-stereo-comfort` (stacked on spec 040's part
A). While developing, run the module's tests (`nnh_tests stereo_ comfort draw_list fades gfx3d`, and `nnh_tool_tests`
for `nnh`); the full suite at stage ends. Deviations found while building go into plan.md as "Stage N refinements".

**Part A** = stages 0–7 (built now, on the PC, the Linux VM and in the 3DS code). **Stage 8** = part A's console
checks (pending: the maintainer only presses Y and answers yes/no). **Stage 9** = part B (stereo for 2D-only games,
Q4), after stage 8.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; every earlier golden unchanged (models `A3BF4EDF`, stereo `B3550D40`, presentation `02D1A0A8`, the raster
golden tests, `dialogue` `30B775F9`, `audio` speech `2611094F`, `determinism` `56A3FAFD`, `particles: PASS C5EF1A84`,
`camera: PASS 5201E6CF`, `queries: PASS 4ACAA177`, `prefabs: PASS 7BB7901E`, `hierarchy: PASS 23DB5C36`,
`pathfinding: PASS 1C0B5992`, `transitions: PASS BFE1D810`, `ui: PASS 30400DA6`, `live` `7A849F13`, localization
`21809981`, the saves goldens, the platformer replay ctest); `python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; models `stereo.nnhs` (`B3550D40`) and `presentation.nnhs` (`02D1A0A8`) PASS in the simulator; the 3DS
  `models` and `hello` `.text` sizes (3ds-release); `sizeof(DrawCommand)` on PC and 3DS — covers FR-17

## Stage 1 — the numbers of stereo (pure)

- [x] **T1.1** `view_depth`, `parallax` (through `make_eyes`), `depth_at_parallax` — files: `include/nnh/gfx3d.hpp`,
  `src/gfx3d/stereo_math.cpp`, `tests/gfx3d/test_stereo_math.cpp` — test: `parallax_equals_eye_difference_grid`,
  `parallax_zero_on_focal_plane`, `parallax_zero_in_one_picture_frames`, `infinity_at_defaults_is_10_39`,
  `depth_round_trip`, `beyond_infinity_is_none`, `none_when_mono_or_ortho` — covers FR-1, FR-2, FR-4 (AC-1)
- [x] **T1.2** `[P]` `pixels_per_unit`, `visible_size`, `set_stereo_intent` — files: `stereo_math.cpp`,
  `test_stereo_math.cpp` — test: `visible_edges_match_to_screen`, `ortho_pixels_per_unit`,
  `intent_6_at_screen_infinity_at_most_8`, `intent_invalid_asserts_and_keeps_camera` — covers FR-3, FR-4 (AC-1)
- [x] **T1.3** `StereoSettings` limits and their checks in `set_camera`; the back cap in `make_eyes` — files:
  `gfx3d.hpp`, `src/gfx3d/eye_setup.cpp`, `camera3d.cpp`, `src/gfx3d/comfort.hpp/.cpp`, `tests/gfx3d/test_comfort.cpp`
  — test: `no_limits_make_eyes_bit_for_bit`, `max_behind_caps_infinity`, `cap_scales_with_slider`,
  `negative_or_nan_limit_asserts` — covers FR-9, FR-11 (AC-4)
- [x] **T1.4** The comfort depth, the fade pair and the cut in `make_eyes`; `comfort_depth` — files: `comfort.cpp`,
  `eye_setup.cpp`, `test_comfort.cpp` — test: `comfort_depth_has_parallax_minus_limit`, `fade_end_is_fade_milder`,
  `fade_wider_than_limit_ends_at_focal`, `eye_near_plane_is_comfort_depth`, `slider_0_no_comfort`,
  `comfort_nearer_than_near_plane_is_0` — covers FR-9, FR-10 (AC-4)
- [x] **T1.5** `[P]` `stereo::eye_shift` and the clamps — files: `include/nnh/stereo.hpp`,
  `src/gfx/stereo_shift.hpp/.cpp`, `tests/gfx/test_stereo_shift.cpp` — test: `odd_parallax_right_eye_takes_pixel`,
  `separation_is_rounded_parallax`, `halves_away_from_zero`, `clamped_to_front_and_back` — covers FR-8, FR-9 (AC-2)

## Stage 2 — 2D at a depth

- [x] **T2.1** Pack `DrawCommand`'s three bools into `flags`; add `int16 parallax` (sentinel = the layer's) — files:
  `src/gfx/draw_list.hpp/.cpp`, `draw2d.cpp`, `draw_text.cpp`, `tests/gfx/test_draw_list.cpp` — test: existing draw
  list tests unchanged; `command_stays_72_bytes` (static assert); `build_copies_parallax_per_item` — covers FR-6,
  FR-17
- [x] **T2.2** Layer table, `ParallaxScope`, the per-frame `any_parallax` flag — files: `src/gfx/stereo_layers.cpp`,
  `gfx_state.hpp`, `tests/gfx/test_stereo_layers.cpp` — test: `layer_parallax_persists_until_reset`,
  `scope_overrides_layer_and_nests`, `bottom_screen_asserts`, `out_of_range_asserts_and_clamps` — covers FR-5, FR-6
- [x] **T2.3** Tile and particle splits carry the parallax; particle ops' `submit` gains `dx` — files:
  `tile_batches.cpp`, `particle_batches.hpp/.cpp`, `draw_list.cpp` — test: `tile_split_parallax`,
  `particle_submit_dx_moves_items` — covers FR-5
- [x] **T2.4** The per-eye shift in `gfx_submit_slice` (items before `draw_2d`, tile quads after `expand`, particles
  by `dx`); the per-item array allocated with 3D on; the fake platform's per-eye logs — files: `gfx_frame.cpp`,
  `gfx_internal.hpp`, `src/gfx3d/screen_pass.cpp`, `engine/platforms/fake/…`, `test_stereo_layers.cpp` — test:
  `layer_6px_eyes_6_apart` (sprite, text, rect, tiles), `other_layers_identical`, `slider_half_3px`,
  `slider_0_one_list_equal_to_today`, `no_3d_frame_unmoved` (part A), `budgets_spent_once`, `debug_pass_unmoved`,
  `front_limit_clamps_layer` — covers FR-5, FR-7, FR-8, FR-9 (AC-2)
- [x] **T2.5** `gfx3d::set_layer_depth` resolved per frame — files: `src/gfx3d/layer_depth.cpp`, `screen_pass.cpp`,
  `test_stereo_layers.cpp` — test: `layer_depth_is_parallax_of_depth`, `follows_camera`, `replaces_pixel_form` —
  covers FR-5 (AC-2)
- [x] **T2.6** A draw at a world point's depth — files: `test_stereo_layers.cpp` — test:
  `scoped_sprite_within_a_pixel_of_eye_to_screen` (slider 1 and 0.5, several points) — covers FR-6 (AC-3)

## Stage 3 — the comfort limit in the 3D pass

- [x] **T3.1** The comfort pair in `prepare()` / `record_fades` (world, overlay, billboards; background untouched) —
  files: `src/gfx3d/fades.hpp/.cpp`, `screen_pass.cpp`, `tests/gfx3d/test_fades.cpp`, `test_comfort.cpp` — test:
  `comfort_pair_replaces_nearer_near_fade`, `draw_turns_blended_only_when_bitten`, `background_unaffected`,
  `no_limit_order_unchanged` — covers FR-9, FR-11
- [x] **T3.2** Pixels: fake rasteriser — files: `tests/gfx3d/test_stereo_pixels.cpp` — test:
  `sphere_steps_never_nearer_than_comfort` (slider 1, 0.5), `slider_0_frames_equal_with_and_without_limit`,
  `far_object_within_max_behind`, `large_triangle_cut_at_comfort_depth` — covers FR-9, FR-10 (AC-4)

## Stage 4 — the readout and zones

- [x] **T4.1** The readout's pure core (spheres, zones, counts) — files: `src/gfx3d/stereo_readout.hpp/.cpp`,
  `tests/gfx3d/test_stereo_readout.cpp` — test: `extremes_and_draw_indices`, `background_at_infinity`,
  `sphere_through_cut_reported_at_cut`, `zone_over_nearest_reports_its_pop_out`, `no_overlap_reads_none`,
  `seven_of_100_frames_over`, `mono_frame_reads_not_stereo` — covers FR-12, FR-13 (AC-5)
- [x] **T4.2** Wiring: `set_hud_zones`, `stereo_readout`, the call in `prepare()` (Debug/Development), empty in
  Release; the overlay line — files: `stereo_readout.cpp`, `screen_pass.cpp`, `gfx3d_ops.cpp`, `gfx/gfx3d_hook.hpp`,
  `src/debug/overlay.cpp` — test: `readout_after_frame` (fake), `overlay_line_format`, `too_many_zones_asserts`;
  pc-release builds a call site and reads zeros — covers FR-12 – FR-14, FR-17 (AC-5)

## Stage 5 — `nnh`

- [x] **T5.1** `[P]` Anaglyph and side by side, pure — files: `tools/nnh/src/remote/stereo_pictures.hpp/.cpp`,
  `tools/nnh/tests/test_stereo_pictures.cpp` — test: `anaglyph_red_left_green_blue_right`,
  `side_by_side_800_wide_halves`, `size_mismatch_refused` — covers FR-15 (AC-6)
- [x] **T5.2** `screenshot NAME anaglyph` — files: `script_parser.cpp`, `script.hpp`, `script_runner.cpp/.hpp`,
  `script_timeline.cpp`, `script_interactive.cpp`, `test_script_parser.cpp`, the runner's tests — test:
  `anaglyph_option_parsed`, `unknown_option_refused`, `five_files_named`, `eyes_unchanged` — covers FR-15 (AC-6)
- [x] **T5.3** `[P]` `nnh run --pc --eye left|right|anaglyph` — files: `tools/nnh/src/cli.cpp`,
  `commands/run_pc.cpp`, `test_cli.cpp` — test: `eye_option_parsed`, `eye_without_pc_refused`,
  `bad_eye_value_refused` — covers FR-16 (AC-6)

## Stage 6 — the example page, scripts and benches

- [x] **T6.1** `examples/models` comfort page: a HUD on layer 12 at −3 px, a 2D reticle in a `ParallaxScope` at its
  target's depth, objects flying past the camera under `max_pop_out = 8`, HUD zones, the readout on the overlay and
  logged (`comfort: nearest … zone … over N/M`); `MODELS_SHOT=comfort` — files: `comfort_scene.hpp/.cpp`,
  `presentation_pages.cpp` or `main.cpp`, `CMakeLists.txt` — test: screenshots of both eyes and the anaglyph read
  back (AC-8)
- [x] **T6.2** Self-check `comfort: PASS <sum>` (parallax grid, eye shifts, comfort depths, a fixed readout) —
  files: `comfort_self_check.cpp/.hpp` — test: the sum equal in pc-debug and pc-release; recorded in the guide —
  covers FR-4
- [x] **T6.3** `tests/comfort.nnhs` (slider 1, 0.5, 0; `screenshot … anaglyph`; `expect` the readout lines and the
  self-check; on the console the six yes/no questions of Q10) and `tests/comfort_bench.nnhs` (frame time with and
  without 2D parallaxes, readout cost for 64 draws, judged in Development) — test: PASS with `nnh run models --pc
  --script` in pc-debug and pc-dev; the five PNGs written — covers FR-14, FR-15 (AC-6, AC-8)
- [x] **T6.4** `nnh run models --pc --eye right` and `--eye anaglyph`: a captured window picture of each, kept in
  `build/logs/` and named in plan.md's results — covers FR-16 (AC-6)

## Stage 7 — docs, review and Linux

- [x] **T7.1** `docs/api/stereo.md` (new, "Experimental in 1.x") and header comments; `docs/api/gfx3d.md` "Stereo"
  (the formula, the functions) and a new "Comfort" section (limits, readout, zones); `docs/api/gfx.md` a pointer to
  2D at a depth; `docs/api/README.md` index — covers AC-10
- [x] **T7.2** Guides: models guide "Comfortable stereo" (where the focal plane goes, a limit of 8 px, the HUD's
  depth, the reticle: 2D draw vs overlay billboard, Q11); the testing guide and `docs/guides/nnh-tool.md`
  (`screenshot NAME anaglyph`, `--eye`) — covers AC-10
- [x] **T7.3** `docs/api/stability.md`: `<nnh/stereo.hpp>` experimental row, `<nnh/gfx3d.hpp>` note (spec 041);
  `CHANGELOG.md` Unreleased line (experimental and stable parts listed); `CLAUDE.md` summary paragraph and build lines;
  `docs/ROADMAP.md` 041 entry "implemented, console checks pending"; spec/plan/tasks status;
  `docs/architecture/decisions.md` D66/D67 "built" — covers XII
- [x] **T7.4** One independent review (nnh-reviewer, with mutations of the new tests) and one `scripts/vm_check.sh
  final` pass together; fixes re-checked with `fast`; the review saved in `docs/reviews/` — covers all
  ([review](../../docs/reviews/2026-12-08-spec-041.md): no blockers; S1 pixel parallaxes follow a capped separation,
  S2 the zone test covers both eyes, S3 three tests from surviving mutations; all fixed test-first)

## Stage 8 — console checks (done 2026-12-08/09/10)

- [x] **T8.1** `nnh run models --script examples/models/tests/comfort.nnhs` on the Old 3DS XL: the self-check sum
  equals the PC's; the readout lines; five PNGs from the console (anaglyph and side by side composed by `nnh`) —
  covers FR-4, FR-14, FR-15 (AC-6, AC-8) — done 2026-12-09: `comfort: PASS 84ADFF09`, readout `-8.00#1 hud -8.00 over
  1/1` at slider 1 and 0.5, the PNGs
- [x] **T8.2** The six yes/no answers (slider 0.5 and 1: the HUD in front and readable; the reticle on its target;
  objects passing the camera never hurt) — covers AC-9 — done 2026-12-10 on the Old 3DS XL (the comfort page, a
  Development build of main 537bc10b): all six yes ("está tudo muito bom", the maintainer)
- [x] **T8.3** `comfort_bench.nnhs` in a Development build: 2D at a depth adds no submission and no measurable frame
  time; readout < 0.05 ms for 64 draws; the numbers into `gfx3d.md` "Costs" with the bench case and date; budgets
  set — covers AC-9 — measured 2026-12-08 (gfx3d.md "Costs"): no extra submission; the readout 0.1191 ms for 64
  draws, over the target; budgets wait for the maintainer
- [x] **T8.4** models `stereo.nnhs` and `presentation.nnhs` again on the console (`B3550D40`, `02D1A0A8`) — covers
  FR-11, FR-17 (AC-7) — done: `stereo.nnhs` `B3550D40` (2026-12-08), `presentation.nnhs` `02D1A0A8` (2026-12-08)

## Stage 9 — part B (after stage 8)

- [ ] **T9.1** Move `set_stereo`/`select_eye` to the 2D contract; a frame with moving 2D parallaxes and no 3D draws
  draws two pictures, without linking 3D (Q4) — files: `contract/nnh/platform/video.hpp`, `video3d.hpp`,
  `engine/platforms/{pc,3ds,fake}/…`, `gfx_frame.cpp` — test: `two_d_only_stereo_two_lists`,
  `two_d_game_links_no_3d` (pc-release `hello` size unchanged) — covers spec Q4
- [ ] **T9.2** A layered 2D example page (−6, 0, +4, +8 px) with its script; console run: yes/no at three slider
  positions and the second picture's cost — covers spec Q4
- [ ] **T9.3** Docs, stability, CHANGELOG, ROADMAP, status for part B
