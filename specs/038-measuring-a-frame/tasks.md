# Tasks 038: Measuring a frame

Status: approved 2026-12-08 (with plan.md, under the maintainer's delegation); part A implemented 2026-12-08 (stages 0–7); [reviewed](../../docs/reviews/2026-12-07-spec-038.md) and checked on Linux (final pass) the same day; **console checks passed** (stage 8, 2026-12-08/09); part B (stage 9) next
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/038-measuring-a-frame` (stacked on spec 039's
part A). While developing, run the module's tests (`nnh_tests measure profile overlay memory probe`, `nnh_tool_tests`
for `nnh`, the assetc tests for the report); the full suite at stage ends. Deviations found while building go into
plan.md as "Stage N refinements".

**Part A** = stages 0–7 (built now, on the PC, the Linux VM and in the 3DS code). **Stage 8** = part A's console
checks (done 2026-12-08/09). **Stage 9** = part B (the measured "Costs", FR-15, FR-16), after
stage 8.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; every earlier golden unchanged (`ui: PASS 30400DA6`, localization `21809981`, `dialogue` `30B775F9`, models
`A3BF4EDF`, stereo `B3550D40`, presentation `02D1A0A8`, comfort `13D25C09`, `pixels` `FBD3587B`, `audio` speech
`2611094F`, `determinism` `56A3FAFD`, `particles: PASS C5EF1A84`, `camera: PASS 5201E6CF`, `queries: PASS 4ACAA177`,
`prefabs: PASS 7BB7901E`, `hierarchy: PASS 23DB5C36`, `pathfinding: PASS 1C0B5992`, `transitions: PASS BFE1D810`,
`live` `7A849F13`, the saves goldens, the platformer replay sum `E445E8B2`, the `reload` check);
`python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; the platformer's `level.nnhs`, `doors.nnhs`, `gate.nnhs` lines in `pc-dev`; the 3DS `hello` `.text` size
  (3ds-release) — covers FR-17 (AC-12's reference)

## Stage 1 — the meter and its verdict

- [x] **T1.1** The slot rule and the verdict, pure — files: `src/measure/slot_rule.hpp/.cpp`,
  `tests/measure/test_slot_rule.cpp` — test: `16_7_is_one_slot`, `34_ms_loses_one`, `17_5_is_late_not_lost`,
  `100_ms_is_stall_losing_five`, `rounding_edges_25_ms`, `verdict_judged_strict_measured_only` — covers FR-1, FR-2
- [x] **T1.2** `FrameMeter`: add, start/stop/reset, skip, counts, average, worst — files: `include/nnh/profile.hpp`,
  `src/measure/frame_meter.cpp`, `tests/measure/test_frame_meter.cpp` — test: `600_frames_pass`, `one_34_fails_judged`,
  `skipped_not_counted`, `stop_keeps_counts`, `works_in_release` (the arithmetic in pc-release) — covers FR-1 (AC-1)
- [x] **T1.3** The meter's line — files: `src/measure/meter_line.cpp`, `test_frame_meter.cpp` — test:
  `line_fits_log_message`, `line_words_pass_fail_measured_only`, `no_frames_line` — covers FR-2 (AC-1)
- [x] **T1.4** Contract `frame_times_judged`; core `frames_judged()` (system ∧ not Debug); fake settable (default
  false), PC false, 3DS true — files: `contract/nnh/platform/system.hpp`, `engine/platforms/*/…`, `platform_fake.hpp`,
  `src/measure/frame_stamps.cpp`, `tests/measure/test_frame_stamps.cpp` — test: `fake_simulator_measured_only`,
  `strict_fails_the_34_ms_window`, `debug_flavour_not_judged` — covers FR-2 (AC-1)
- [x] **T1.5** The present point and `update()`: stamps ④ in `frame()` and paused ticks, `last_frame_interval()`;
  Release takes no stamp and `update()` is empty — files: `src/measure/frame_stamps.hpp/.cpp`, `app/app.cpp`,
  `app/dev_pause.cpp`, `test_frame_stamps.cpp` — test: `interval_between_present_points` (fake clock advanced in
  `begin_frame`), `paused_ticks_give_intervals`, `meter_update_reads_interval` — covers FR-1, FR-17

## Stage 2 — one copy (the platformer)

- [x] **T2.1** The door and replay runs use `profile::FrameMeter`; `frame_meter.*` and its test removed — files:
  `examples/platformer/door_run.*`, `replay_run.*`, `replay.cpp`, `CMakeLists.txt`, `tests/CMakeLists.txt` — test: the
  replay ctest (sum `E445E8B2`), `doors.nnhs` and `level.nnhs` in the simulator (`60 Hz PASS (measured only)`; the
  `expect` lines changed in the same commit) — covers FR-3 (AC-2)
- [x] **T2.2** The gate's trials measure with the meter (`slots_lost` for the search, the verdict for its last line)
  — files: `gate_run.*`, `bench.cpp`, `tests/platformer/test_gate_run.cpp` — test: the existing gate tests with frame
  times in `Duration`; `gate.nnhs`, `zoom_gate.nnhs` in the simulator — covers FR-3 (AC-2)
- [x] **T2.3** The testing guide's 60 Hz section uses the meter (one rule, the verdict words) — files:
  `docs/guides/testing-on-the-console.md` — covers FR-3

## Stage 3 — where the frame went

- [x] **T3.1** The parts' split, pure — files: `src/measure/frame_parts.hpp/.cpp`, `tests/measure/test_frame_parts.cpp`
  — test: `parts_add_up_to_interval`, `gpu_split_wait`, `gpu_beyond_wait_clamped`, `gpu_unknown_wait_one_part`,
  `load_reported_apart` — covers FR-8 (AC-5)
- [x] **T3.2** Contract `gpu_frame_time`; stamps ①–③; `frame_parts()`, `can_measure_gpu()`; fake settable, PC false,
  3DS `C3D_GetDrawingTime()` — files: `contract/nnh/platform/video.hpp`, `engine/platforms/3ds/src/gpu_time_3ds.cpp`,
  `pc/…`, `fake/…`, `app.cpp`, `dev_pause.cpp`, `test_frame_parts.cpp` — test: `fake_frames_parts_add_up`,
  `fake_gpu_unknown_capability_false` — covers FR-8 (AC-5)
- [x] **T3.3** `profile::scope(name, out)` — files: `src/debug/profiler.cpp`, `tests/debug/test_profile_scope.cpp` —
  test: `engine_scope_found_by_text`, `unknown_name_false` — covers FR-9 (AC-5)
- [x] **T3.4** [P] Submissions of a four-submesh mesh — files: `tests/gfx3d/test_submeshes.cpp` — test:
  `four_submeshes_one_draw_four_submissions` — covers FR-10 (AC-6)

## Stage 4 — headroom

- [x] **T4.1** `busy()` and the fake clock's step per read — files: `src/measure/busy.cpp`, `platform_fake.hpp`,
  `engine/platforms/fake/src/time_fake.cpp`, `tests/measure/test_busy.cpp` — test: `busy_500us_within_one_step`,
  `busy_over_100ms_asserts`, `release_busy_empty` — covers FR-7 (AC-3)
- [x] **T4.2** The search, pure — files: `src/measure/headroom_search.hpp/.cpp`, `tests/measure/test_headroom_search.cpp`
  — test: `finds_headroom_within_one_step` (fixed cost 10 ms + load), `confirmations_counted`, `step_down_on_failed_confirm`,
  `drifting_clock_inconclusive`, `losing_baseline_none`, `window_count_under_budget` — covers FR-4 (AC-3)
- [x] **T4.3** The engine side: start/cancel/result, the load after the present point, the internal meter, the line
  — files: `src/measure/headroom_run.cpp`, `meter_line.cpp`, `app.cpp`, `dev_pause.cpp`,
  `tests/measure/test_headroom_run.cpp` — test: `probe_on_fake_frames_finds_headroom`, `probe_while_paused_uses_ticks`,
  `start_twice_refused`, `result_line_measured_only`, `release_start_false` — covers FR-4, FR-5 (AC-3)
- [x] **T4.4** The wire: message 18, record 16 — files: `src/remote/probe_wire.hpp/.cpp`, `remote_wire.*`,
  `tests/remote/test_probe_wire.cpp` — test: `probe_message_round_trip`, `out_of_range_rejected`,
  `result_record_round_trip`, `record_length_exact` — covers FR-6
- [x] **T4.5** The session: a Probe message starts a probe, the record follows its end — files:
  `src/remote/remote_probe.cpp`, `remote_session.cpp`, `tests/remote/test_remote_probe.cpp` — test:
  `message_starts_probe_record_sent`, `no_record_without_message`, `cancel_message` — covers FR-6
- [x] **T4.6** `nnh`: the `.nnhs` line and the typed command — files: `tools/nnh/src/remote/script.hpp`,
  `script_parser.cpp`, `script_probe.cpp`, `script_runner_probe.cpp`, `script_interactive.cpp`,
  `tools/nnh/tests/test_script_probe.cpp` — test: `parse_headroom_options`, `strict_1_5_fails_expect_2`,
  `strict_1_5_passes_expect_1`, `measured_only_passes`, `inconclusive_fails_expect`, `typed_command_prints_line` —
  covers FR-6 (AC-3)
- [x] **T4.7** `examples/models` probe mode (empty frame, a known 2 ms load by `busy`, a boolean live value hiding a
  part) and `tests/probe.nnhs` (running, then paused with the part `set` off and on) — files:
  `examples/models/probe.cpp`, `main.cpp`, `tests/probe.nnhs` — test: `probe.nnhs` PASS in the simulator (measured
  only) — covers FR-5, FR-6 (AC-3; AC-4 on the console, stage 8)

## Stage 5 — `operator new`

- [x] **T5.1** `note_new`, the per-frame snapshot, `counting_new`; the test framework's counter calls `note_new` —
  files: `src/measure/new_count.cpp`, `tests/framework/alloc_counter.cpp`, `tests/measure/test_new_count.cpp` — test:
  `one_new_per_frame_reads_one`, `600_over_600_frames`, `not_counting_reads_zero` — covers FR-12 (AC-7)
- [x] **T5.2** The opt-in library and `COUNT_NEW` — files: `src/measure/count_new_hook.cpp`, `engine/core/CMakeLists.txt`,
  `cmake/nnh_add_game.cmake`, `examples/foundation/…`, `examples/foundation/tests/news.nnhs` — test: `news.nnhs` in the
  simulator (`news: 1 per frame, 600 over 600 frames`); a test game with its own `operator new` calling `note_new()`
  links and runs (ctest `count_new_own_operator`) — covers FR-12 (AC-7)

## Stage 6 — the Frame page, VRAM, model numbers

- [x] **T6.1** The overlay's Frame page: the parts as a bar, lost slots and stalls since opened, `new` last frame,
  memory per region with VRAM — files: `src/measure/frame_page.cpp`, `src/debug/overlay_pages.*`,
  `tests/debug/test_frame_page.cpp` — test: `cycle_stats_frame_tunables_watches`, `lost_slots_since_opened`; a
  simulator screenshot — covers FR-11 (AC-10)
- [x] **T6.2** Contract `region_reserved`; `region_stats` includes it; the `targets` tag; 3DS target bytes; the PC the
  same numbers; fake settable — files: `contract/nnh/platform/memory.hpp`, `include/nnh/memory.hpp`,
  `src/memory/memory.cpp`, `engine/platforms/3ds/src/memory_reserved_3ds.cpp`, `pc/…`, `fake/…`,
  `tests/memory/test_region_reserved.cpp` — test: `reserved_in_region_stats`, `targets_tag_reads_reserved`,
  `sum_of_tags_is_total`, `pc_reports_3ds_target_bytes` — covers FR-13 (AC-8)
- [x] **T6.3** `examples/models` logs `vram:` (targets, total, sum of tags) in check mode; `tests/vram.nnhs` — files:
  `examples/models/…`, `tests/vram.nnhs` — test: `vram.nnhs` PASS in the simulator — covers FR-13 (AC-8 on the console)
- [x] **T6.4** [P] The model report: `nnh-assetc mesh --report FILE`, the build passes `nnh_meshes/<name>.txt`; the
  shared-vertex fixture — files: `tools/assetc/src/mesh_report.hpp/.cpp`, `convert_mesh.cpp`, `cmake/nnh_assets.cmake`,
  `tests/data/gltf/shared_submeshes.gltf`, `tools/assetc/tests/test_mesh_report.cpp` — test:
  `report_equals_engine_counts`, `shared_vertices_both_counts`, `report_never_packed` — covers FR-14 (AC-9)

## Stage 7 — Release, docs, review

- [x] **T7.1** Release: an example calling the meter, the probe, `busy`, the parts and the `new` count builds in
  `pc-release` and `3ds-release`; `scripts/check_release_strings.sh` finds none of the spec's strings; `hello`'s
  Release `.text` = stage 0's — files: plan.md ("Stage 7 results") — covers FR-17 (AC-12)
- [x] **T7.2** `examples/models/tests/parts.nnhs` (the Q1 spike: a fill-heavy and a draw-heavy case of the same CPU
  time, screenshots of the Frame page) and the measured cost of the stamps (a bench line) — files: `examples/models/…`
  — covers FR-8 (AC-5 on the console), constraint V
- [x] **T7.3** Docs: `docs/api/profile.md` (meter, verdict, probe, parts, scopes with the engine's scope names, `new`),
  `memory.md` (what each region counts and does not), `gfx3d.md` (submissions; the "Costs" numbers keep their
  conditions until part B), `docs/guides/testing-on-the-console.md` (`headroom`), `docs/guides/models.md` (the
  report), `docs/architecture/foundation.md`, `docs/tech/cmake.md` (`COUNT_NEW`), header comments — covers FR-8,
  FR-9, FR-12 – FR-14 (AC-11 in part)
- [x] **T7.4** `docs/api/stability.md` (the new parts of `<nnh/profile.hpp>` and `<nnh/memory.hpp>` experimental; the
  `.nnhs` line and the typed command stable from their release), `CHANGELOG.md` (Unreleased: the meter, the probe, the
  parts, `COUNT_NEW`, `region_stats(Vram)` now counts the targets), `docs/ROADMAP.md` (038 part A implemented,
  **console checks pending**), `CLAUDE.md`'s summary and commands, specs/README.md — covers FR-17
- [x] **T7.5** One independent review and one `final` Linux pass (VM 120), then fixes re-checked with `fast`; spec,
  plan and tasks status → part A implemented, console checks pending — done 2026-12-08
  ([review](../../docs/reviews/2026-12-07-spec-038.md): three findings fixed, `count_new_nothrow`,
  `headroom_settle_frames_left_out`, `probe/judge`)

## Stage 8 — part A's console checks (done 2026-12-08/09)

- [x] **T8.1** AC-2: `level.nnhs`, `doors.nnhs`, `gate.nnhs` (3ds-dev) give the PASS or FAIL they gave before (all
  PASS 2026-12-08: replay `E445E8B2` at 60 Hz, ten irises at 60 Hz, gate 4 layers + 300 sprites 0 slots lost; limits
  6 layers, 600 sprites)
- [x] **T8.2** AC-4: `examples/models/tests/probe.nnhs`: empty vs 2 ms load differ by 2 ms within one grid step; two
  runs agree within one step; a case under 30 s; held frame with a part off = running difference — judged by the
  example itself since the review: the script's last line expects `probe: judge ...: PASS` (3ds-dev) — done
  2026-12-09: `probe: judge agree 0.00 load 2.25 ship 0.00/0.00 grid 0.25 ms, 841 frames: PASS`
- [x] **T8.3** AC-5 and the Q1 spike: `parts.nnhs`: the Frame page's GPU share larger for the fill case; citro3d's time
  usable or the one-line fallback (`gpu_frame_time` false); the stamps' measured cost into `profile.md` — done
  2026-12-09: GPU 7.68 ms (fill) against 1.52 ms (draws), citro3d's time kept; a clock read 5.1 µs, 20.41 µs a frame
- [x] **T8.4** AC-7: `examples/foundation/tests/news.nnhs` on the console; AC-8: `vram.nnhs` (targets not 0, sum of tags
  = total; compared with `vramSpaceFree()`); AC-10: the Frame page photo or screenshot — done: `news` 1 per frame,
  600 over 600 (2026-12-08); `vram: targets 1996800 total 1996800 other 0: PASS` (2026-12-09; no `vramSpaceFree()` figure in the log); the Frame page in
  `parts.nnhs`' screenshots

## Stage 9 — part B: the measured "Costs" (after stage 8)

- [ ] **T9.1** Name the bench cases (`examples/models` bench and presentation bench, `examples/text` cached bench,
  the platformer bench, a 2D fill case): the empty frame's floor, a small draw, a submesh, consecutive draws, full
  screens of opaque and blended pixels in 3D and 2D, the second eye, text and sprites over 3D — covers FR-15, FR-16
- [ ] **T9.2** One console session with the probe; the numbers with their case, date and conditions (CPU and GPU
  apart) into `docs/api/gfx3d.md`, `gfx.md`, `text.md`; the present 110 µs number replaced or kept with its conditions
  — covers FR-15, FR-16 (AC-11)
- [ ] **T9.3** Specs 035, 039, 040, 041, 042's costs follow the same rule (their pages name their cases) — covers FR-16
