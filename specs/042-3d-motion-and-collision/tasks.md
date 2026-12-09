# Tasks 042: 3D motion and collision

Status: approved 2026-12-08 (with plan.md, under the maintainer's delegation); **part A implemented 2026-12-08 (stages
0–7 on the PC and Linux, reviewed), console and Linux checks passed, budgets set**; stage 8: T8.1 passed, T8.2's budgets set
2026-12-09 and its re-run passed the same day
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/042-3d-motion-and-collision`. While developing,
run the module's tests (`nnh_tests curve_ cursor_ collision3d_ tween3d_ data_vec3 data_mesh schema_`); the full
suite at stage ends. Deviations found while building go into plan.md as "Stage N refinements".

**Part A** = stages 0–7 (built now, on the PC and the Linux VM). **Stage 8** = the console checks (pending: the
maintainer only presses Y). **Part B** = later work, listed at the end. The spec is sized for one part: if time runs
out, stage 5 (data) may follow in the next session, and the example then builds its course in code until it lands.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; `3ds-release` `hello.3dsx` SHA-256 identical to T0.1's (a 2D game links none of this); every earlier
golden unchanged (the platformer replay ctest, `particles` `C5EF1A84`, `queries` `4ACAA177`, `prefabs` `7BB7901E`,
`hierarchy` `23DB5C36`, `pathfinding` `1C0B5992`, `transitions` `BFE1D810`, `ui` `30400DA6`, `live` `7A849F13`,
`determinism` `56A3FAFD`, models `A3BF4EDF`, stereo `B3550D40`, presentation `02D1A0A8`, comfort `13D25C09`, the
data example's sum, the saves and localization goldens); `python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; SHA-256 of `3ds-release` `hello.3dsx`; `nm -C` of `pc-release` `hello` and `platformer`; the memory tags in
  use (headroom for `curve`) — covers the guards

## Stage 1 — the curve (FR-1, FR-2, FR-5, FR-7)

- [x] **T1.1** `CurveDesc`, `bytes_for`, validation with the messages of FR-5 (count, non-finite, repeated point
  including last-to-first when closed, samples 8..64), `create`/`create_in`/move/destroy, tag `curve` — files:
  `engine/core/include/nnh/curve.hpp`, `engine/core/src/curve/curve_block.hpp`, `curve_create.cpp`,
  `engine/core/CMakeLists.txt`, `tests/curve/test_curve_create.cpp`, `tests/CMakeLists.txt` — test:
  `curve_refuses_three_points`, `curve_names_the_repeated_point`, `curve_names_the_nan_point`,
  `curve_create_in_allocates_nothing`, `curve_bytes_for_matches_the_block` — covers FR-1, FR-5, AC-3
- [x] **T1.2** The segment pyramid (position and tangent, local terms, phantom ends, closed wrap) — files:
  `curve_segment.hpp`, `curve_segment.cpp`, `tests/curve/test_curve_segment.cpp` — test:
  `curve_passes_through_every_point` (open, closed), `curve_tangent_matches_a_difference_quotient`,
  `curve_far_from_the_origin_keeps_its_steps` (coordinates near 5,000) — covers FR-1
- [x] **T1.3** The arc-length table and the locate step (binary search, three Newton steps); `length`,
  `point_distance`, `position_at`, `tangent_at`, the param queries — files: `curve_create.cpp`, `curve_locate.cpp`,
  `curve_queries.cpp`, `tests/curve/test_curve_distance.cpp`, `tests/curve/test_curve_shape.cpp` — test:
  `curve_equal_steps_within_a_tenth_of_a_percent` (short segment between long ones, 1,000 steps),
  `curve_length_matches_dense_integration`, `curve_closed_returns_to_its_start`,
  `curve_param_and_distance_agree`, `curve_tangent_never_reverses` (10,000 samples), `curve_does_not_cross_itself`,
  `curve_samples_8_and_64`, `curve_clamps_and_wraps`, `curve_goldens_same_bits_under_flush` — covers FR-1, FR-2,
  FR-7, AC-1
- [x] **T1.4** [P] `REFERENCES.md` entries (Barry and Goldman 1988; Yuksel, Schaefer and Keyser 2011) — files:
  `docs/REFERENCES.md` — covers IX

## Stage 2 — frame, nearest point, cursor (FR-3, FR-4, FR-6)

- [x] **T2.1** The basis helper shared with `look_rotation` (no behaviour change: its tests unchanged) and
  `frame_at` — files: `engine/core/src/math3d/frame_basis.hpp`, `frame_basis.cpp`, the quaternion source that uses
  it, `curve_queries.cpp`, `tests/curve/test_curve_frame.cpp` — test: `curve_frame_is_orthonormal` (1,000
  distances), `curve_frame_never_flips`, `curve_frame_vertical_stretch_is_documented` (±z: +z along +up; never NaN), the existing
  `math3d` tests and goldens unchanged — covers FR-3, AC-2
- [x] **T2.2** Both `nearest` — files: `curve_nearest.cpp`, `tests/curve/test_curve_nearest.cpp` — test:
  `curve_nearest_round_trips_sampled_points` (500), `curve_nearest_matches_brute_force_off_the_curve`,
  `curve_nearest_window_agrees_inside` — covers FR-4, AC-2
- [x] **T2.3** `CurveCursor`: profile validation, `advance`, Stop/Loop/Bounce, `reached_end`, the kept sample hint,
  `position`/`frame` — files: `curve.hpp`, `curve_cursor.cpp`, `tests/curve/test_curve_cursor.cpp` — test:
  `cursor_three_stretch_goldens`, `cursor_stop_loop_bounce`, `cursor_reached_end_on_one_frame`,
  `cursor_by_hand_on_a_step_clock` (3/10, 30 of 100 frames), `cursor_hint_gives_the_same_bits`,
  `cursor_rejects_a_descending_profile`, `static_assert` ≤ 32 bytes — covers FR-6, FR-7, AC-4
- [x] **T2.4** [P] `fuzz_curve_ops` (arbitrary points, descs and queries: no crash, valid curves give finite
  results) in the mini-fuzz and as a libFuzzer stub — files: `tests/fuzz/fuzz_curve_ops.cpp`,
  `tests/fuzz/libfuzzer_curve_ops.cpp`, `tests/fuzz/fuzz_targets.*`, `tests/CMakeLists.txt` — covers X

## Stage 3 — shape tests (FR-8 to FR-11)

- [x] **T3.1** Move `Sphere`/`Aabb3` to `<nnh/collision3d.hpp>`, add `Plane`, `Hit3`; `mesh.hpp` includes it; the
  overlaps and `contains` — files: `engine/core/include/nnh/collision3d.hpp`, `engine/core/include/nnh/mesh.hpp`,
  `engine/core/src/collision3d/overlaps3d.cpp`, `engine/core/CMakeLists.txt`,
  `tests/collision3d/test_overlaps3d.cpp` — test: `overlaps3d_every_pair`, `overlaps3d_touching_overlaps`,
  `contains_on_the_boundary`; every 3D example still builds unchanged — covers FR-8
- [x] **T3.2** Rays against sphere, box, plane — files: `raycast3d.cpp`, `tests/collision3d/test_raycast3d.cpp` —
  test: `raycast3d_tangent_hits`, `raycast3d_inside_hits_at_zero`, `raycast3d_parallel_misses`,
  `raycast3d_behind_misses`, `raycast3d_max_distance`, `raycast3d_box_edge_and_corner`,
  `raycast3d_zero_direction_misses`, `raycast3d_golden_distances` (bit for bit, plain and under flush) — covers
  FR-9, FR-10, FR-7, AC-5
- [x] **T3.3** Segments and the moving sphere — files: `casts3d.cpp`, `tests/collision3d/test_casts3d.cpp` — test:
  `segment_cast_does_not_tunnel`, `segment_cast_zero_length_is_a_point_test`, `segment_cast_fraction`,
  `sphere_cast_shot_with_a_radius`, the first game's seven cases as one table — covers FR-9, FR-10, AC-5
- [x] **T3.4** Sphere views and their queries — files: `sphere_view.cpp`, `collision3d.hpp`,
  `tests/collision3d/test_sphere_view.cpp` — test: `sphere_view_first_hit_is_nearest_unmasked` (64 spheres),
  `sphere_view_all_sorted_ties_by_index`, `sphere_view_reports_the_total_beyond_capacity`,
  `sphere_view_member_pointers_and_layer_enum`, `sphere_view_ignore`, `spheres_overlapping_*` — covers FR-11, AC-6

## Stage 4 — tweens (FR-12)

- [x] **T4.1** `Vec3` kind (forward declaration, pack/write, three components) — files:
  `engine/core/include/nnh/detail/tween_detail.hpp`, `engine/core/include/nnh/tween.hpp`,
  `engine/core/src/tween/tween_values.cpp`, `tests/tween/test_tween3d.cpp`, `tests/tween/tween_light_check.cpp` —
  test: `tween_vec3_goldens`, `tween_vec3_loops_and_yoyo`, `tween_vec3_setter_and_sequence`,
  `tween_header_keeps_vec3_incomplete` (compile check) — covers FR-12, AC-7
- [x] **T4.2** `Quat` kind through the hook (`tween_use_quat`, short way at the start, `by` = delta × start,
  normalised `nlerp` write) — files: `tween_detail.hpp`, `tween.hpp`, `tween_values.cpp`,
  `engine/core/src/tween/tween_quat.cpp`, `engine/core/CMakeLists.txt`, `tests/tween/test_tween3d.cpp` — test:
  `tween_quat_goldens`, `tween_quat_goes_the_short_way` (more than half a turn), `tween_quat_by`,
  `tween_quat_yoyo_and_scene_binding`, `tween_quat_result_is_unit`; `nm` of `pc-release` `tweens` shows no
  `tween_quat` symbol — covers FR-12, FR-16, AC-7

## Stage 5 — data (FR-13 to FR-15)

- [x] **T5.1** `FieldKind::Vec3` (append), deduction, `.min`/`.max` per component, apply, schema write and
  fingerprint; `nnh-assetc` `vec3` kind and `[x, y, z]` values with per-component range messages — files:
  `engine/core/include/nnh/data.hpp`, `detail/data_schema.hpp`, `detail/data_kinds.hpp`, `detail/data_tables.hpp`,
  `engine/core/src/data/data_apply.cpp`, `schema_write.cpp`, `schema_fingerprint.cpp`,
  `tools/assetc/src/schema_read.cpp`, `tools/assetc/src/data_values.cpp`, `tests/data_assets/test_data_vec3.cpp`,
  `tests/data/data_assets/vec3_*` — test: `data_vec3_loads_its_bits`, `data_vec3_list`,
  `data_vec3_component_out_of_range` (`file:line`), `data_vec3_wrong_shape` — covers FR-13, AC-8
- [x] **T5.2** `MeshRef`: `DataRefKind::Mesh`, `path(MeshRef)`, the converter's mesh catalogue (`.gltf`, `.glb`),
  "did you mean", the index's mesh group (version 2 in the reserved field; version 1 still read), reload unchanged
  — files: `data.hpp`, `detail/data_access.hpp`, `engine/core/src/data/index_format.hpp`, `index_validate.cpp`,
  `data_index.cpp`, `tools/assetc/src/data_refs.cpp`, `data_index_build.cpp`, `tests/data_assets/…`,
  `tests/data/data_assets/mesh_ref_*`, `tests/fuzz/fuzz_data_index.cpp` (seeds) — test:
  `data_mesh_ref_path`, `data_mesh_ref_unknown_model_did_you_mean` (`no model 'models/dronee' ... did you mean
  'models/drone'?`), `data_mesh_ref_is_an_image_not_a_model`, `index_v1_still_reads`; `fuzz_data` and
  `fuzz_data_index` clean — covers FR-14, AC-8, X
- [x] **T5.3** The size limit in `check_schema` (size, limit, three largest members), the `static_assert` removed;
  core's loader still refuses an oversized description — files: `detail/data_tables.hpp`,
  `engine/core/src/data/schema_check.cpp`, `tests/data_assets/test_schema_check.cpp`, a fixture struct — test:
  `schema_oversized_struct_names_size_and_largest_members`, `schema_size_table_matches_the_fixture` (the size worked
  out from `data.md`'s table) — covers FR-15, AC-8, AC-12

## Stage 6 — the example (AC-9, AC-10, AC-11)

- [x] **T6.1** `examples/rail`: a course data type (points as `List<Vec3, N>`, stretches, markers with `Vec3` and
  `MeshRef`), `models/` copied from `examples/models` (engine-made, zlib), the showcase (a ship on the curve with
  its frame, markers, shots tested by segment against spheres, a touch picking a sphere by `gfx3d::screen_ray`),
  `RAIL_SHOT=course|markers|shots|pick` — files: `examples/rail/*`, `examples/CMakeLists.txt` — test: screenshots
  read back — covers AC-9
- [x] **T6.2** The self-check mode (`RAIL_DEMO=check`): one checksum over 50,000 operations (curve queries, cursor
  steps, shape tests, tweens), 3D drawing off (`max_draws_3d` 0), `COUNT_NEW` reading 0 `new` calls after creation;
  golden recorded on the PC and confirmed on Linux — files: `examples/rail/self_check.*`, `examples/rail/main.cpp` —
  covers FR-7, FR-16, AC-9
- [x] **T6.3** `tests/check.nnhs` (the sum, a scripted flight's position lines, a touch pick, a screenshot per
  `RAIL_SHOT`) and `tests/bench.nnhs` (`bench curve`, `bench shapes`, `bench tweens` lines; judged in Development
  on the console, measured only in the simulator) — files: `examples/rail/tests/*.nnhs`, `examples/rail/bench.*` —
  test: `nnh run rail --pc --script ...` PASS — covers AC-10, AC-11

## Stage 7 — docs, review, Linux

- [x] **T7.1** `docs/api/curve.md` and `docs/api/collision3d.md` (experimental markers; the edge table; the
  determinism range; the error bound per sample density; costs "pending the console run, bench case named");
  `tween.md` (`Vec3`, `Quat`), `data.md` (the new kinds and the size table of every field kind: FR-15),
  `math3d.md` and `mesh.md` (where `Sphere`/`Aabb3` live), `pathfinding.md` ↔ `curve.md` cross-links (FR-6), the
  models guide's "moving things in 3D", `docs/api/README.md` index — covers FR-15, AC-12, VIII
- [x] **T7.2** `docs/api/stability.md`: rows for the two new headers (experimental), `tween.hpp` and `data.hpp`
  as "stable with experimental parts", the experimental list; the written data forms named stable from their
  release — covers XII
- [x] **T7.3** `CHANGELOG.md` Unreleased line; `docs/ROADMAP.md` (042 implemented, **console checks pending**);
  `CLAUDE.md` module paragraph and build lines (`nnh run rail [--pc] --script ...`); `specs/README.md` row
- [x] **T7.4** ([review](../../docs/reviews/2026-12-07-spec-042.md), 2026-12-08) One independent review (`nnh-reviewer`) and one `final` Linux pass together
  (`scripts/vm_check.sh final`, `FUZZ="tests/fuzz_curve_ops tests/fuzz_data tests/fuzz_data_index"`); fixes
  re-checked with `fast`; the review in `docs/reviews/`
- [x] **T7.5** spec, plan and tasks status → implemented, console checks pending

## Stage 8 — console checks (done)

- [x] **T8.1** `nnh run rail --script examples/rail/tests/check.nnhs` on the Old 3DS XL: the self-check sum equals
  the PC's and Linux's (FR-7), flight lines, pick, PNGs looked at — covers AC-10 — done 2026-12-08: `rail: PASS
  394CAD74`
- [x] **T8.2** `nnh run rail --script examples/rail/tests/bench.nnhs` (Development): the three costs and 60 Hz; the
  budgets replace the targets in `curve.md`, `collision3d.md` and `tween.md` with the bench case and the date. A
  smaller table does not make a query cheaper (the review found that the three Newton steps dominate and do not
  depend on S): if the curve misses 0.2 ms, the budget is set from the run, and a cheaper query (fewer Newton steps,
  which changes the bits and the error bound) is a new decision — covers AC-11, Q5. **2026-12-08:** curve 1.9473 ms,
  shapes 1.9055 ms, tweens vec2 0.1999 / vec3 0.2134 / quat 0.2734 ms: FAIL against the targets; **decided by the
  maintainer (2026-12-09): budgets 2.5 ms, 2.4 ms, 1.7 ×**, written into the three pages. **2026-12-09:** the re-run with them PASS (curve 1.9458 ms, shapes 1.9052 ms, quat 1.37 ×)

## Part B (later, not planned here)

- A 3D camera rig and 3D parent-and-child transforms (their own specs, Q1).
- If a game asks: a rotation kind in data files (Q7, its unit), more reference kinds (Q8), box views (Q6), a
  carried frame or a roll per point (Q4), more curve kinds (Q2), 2D curves (Q3).
