# Tasks 037: Deterministic game-logic kit

Status: **implemented, console and Linux checks passed, budgets set**: part A (stages 0–8) done 2026-12-07 on the PC and Linux,
with the independent review and the `final` Linux pass ([review](../../docs/reviews/2026-12-07-spec-037.md)); stage 9:
T9.1 and T9.2 done; B0 done 2026-12-09; the rest of part B later. Approved 2026-12-07 (with plan.md, under
the maintainer's delegation)
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/037-deterministic-logic-kit`. While developing,
run the module's tests (`nnh_tests random_ hash_ checksum_ smooth_ step_clock_ blend_ logic3d_ floats_ float_env`);
the full suite at stage ends. Deviations found while building go into plan.md as "Stage N refinements".

**Part A** = stages 0–8 (built now, on the PC and the Linux VM). **Stage 9** = the console checks (pending: the
maintainer only presses Y). **Part B** = later work, listed at the end.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; `3ds-release` `hello.3dsx` SHA-256 identical to T0.1's; every earlier golden unchanged (`particles: PASS
C5EF1A84`, `camera: PASS 5201E6CF`, `queries: PASS 4ACAA177`, `prefabs: PASS 7BB7901E`, `hierarchy: PASS 23DB5C36`,
`pathfinding: PASS 1C0B5992`, `transitions: PASS BFE1D810`, `ui: PASS 30400DA6`, `live` `7A849F13`, the models
self-check `A3BF4EDF` and stereo `B3550D40`, the saves and localization goldens, the platformer replay ctest);
`python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; SHA-256 of `3ds-release` `hello.3dsx`; size and `nm -C` of `pc-release` `hello` — covers the guards
- [x] **T0.2** Measure the include cost of `math.hpp`, `<type_traits>` and `<bit>` alone in an empty file (they
  decide how float bits are read in `checksum.hpp`) — files: plan.md — test: timings recorded — covers III
- [x] **T0.3** The "before" half of AC-8: run the full `ctest` and every example's `--pc` check script as the tree is
  (no mode yet), keep the result lines in `build/logs/037-before.txt` — files: plan.md — covers FR-16

## Stage 1 — random numbers and the hash

- [x] **T1.1** `Random`: PCG32 seeding and `next()`; confirm the reference values of (42, 54) against the published
  demo output first — files: `engine/core/include/nnh/random.hpp`, `tests/random/test_random.cpp`,
  `tests/CMakeLists.txt`, `docs/REFERENCES.md` — test: `random_matches_the_reference`, `random_golden_seeds`,
  `random_copy_continues`, `static_assert`s — covers FR-1, FR-3
- [x] **T1.2** `below`, `range` (int, closed), `unit`, `range` (float), `chance`, `sign` — files: the same —
  test: `random_below_is_unbiased_at_the_bounds` (100,000 draws reach 0 and n−1, never n), `random_range_*`,
  `random_unit_is_below_one`, `random_chance_0_and_1` — covers FR-1
- [x] **T1.3** `[P]` `hash`, `hash_unit` — files: `random.hpp`, `tests/random/test_hash.cpp` — test:
  `hash_goldens_one_two_three`, `hash_missing_integers_are_zero`, `hash_unit_in_range` — covers FR-2, FR-3
- [x] **T1.4** FR-4's proof — files: none changed in `engine/core/src/core/mix32.hpp` and
  `src/particles/particle_random.hpp` (`git diff --stat`) — test: the particles and camera goldens — covers FR-4

## Stage 2 — the checksum

- [x] **T2.1** `Checksum::add` for integers, enums, bool, `float`, `double`; NaN folding — files:
  `engine/core/include/nnh/checksum.hpp`, `tests/checksum/test_checksum.cpp` — test: `checksum_golden_list`,
  `checksum_order_matters`, `checksum_small_integers_fold_as_32_bits`, `checksum_zero_signs_differ`,
  `checksum_nans_fold_as_one` — covers FR-7
- [x] **T2.2** The feed rule (`nnh_checksum_feed` by argument-dependent lookup), `Vec2`, `add_bytes` — files: the
  same, `tests/compile/checksum_padded_struct.cpp`, `tests/CMakeLists.txt` (a `WILL_FAIL` build test) — test:
  `checksum_feeds_a_game_struct`, `checksum_bytes_equal_integers`, ctest `checksum_rejects_a_padded_struct` —
  covers FR-7
- [x] **T2.3** `hex8` — files: the same — test: `hex8_prints_eight_upper_case_digits` (`6056F862`, `0000001A`) —
  covers FR-8

## Stage 3 — smoothing

- [x] **T3.1** `approach` and `smooth` for `float` — files: `engine/core/include/nnh/smooth.hpp`,
  `tests/smooth/test_smooth.cpp` — test: `smooth_lands_the_game_reproduction` (0.65 → 0, 0.2, 1,000 frames;
  `fpclassify` each frame), `smooth_lands_without_progress_near_1000`, `smooth_stays_on_the_target`,
  `approach_never_passes` — covers FR-5, FR-6
- [x] **T3.2** `Vec2` forms (per coordinate; `approach` along the line) — files: the same,
  `tests/smooth/test_smooth_vec2.cpp` — test: `smooth_vec2_lands_each_coordinate`, `approach_vec2_step_length`,
  `approach_vec2_lands_exactly` — covers FR-5, FR-6
- [x] **T3.3** Angles: `angle_difference`, `approach_angle`, `smooth_angle` — files: the same,
  `tests/smooth/test_smooth_angle.cpp` — test: `angle_difference_short_way`, `smooth_angle_across_the_wrap`,
  `angle_results_stay_in_range` — covers FR-5

## Stage 4 — step clocks and blending

- [x] **T4.1** `StepClock`: `advance`, rates, the cap — files: `engine/core/include/nnh/step_clock.hpp`,
  `tests/step_clock/test_step_clock.cpp` — test: `step_clock_3_10_pattern` (frames 4, 7, 10, 14, …; 30 in 100),
  `step_clock_rate_0_and_2`, `step_clock_cap_at_rate_100`, `step_clock_bad_denominator`, `static_assert`s —
  covers FR-9
- [x] **T4.2** `set_rate` (remainder rescaled, seen by the next `advance`), `hold` — files: the same — test:
  `step_clock_rate_change_shows_next_frame`, `step_clock_hold_delays_by_12`, `step_clock_hold_during_hold`,
  `step_clock_independent_clocks` — covers FR-9, FR-10, FR-12
- [x] **T4.3** `alpha`, `blend` (`float`, `Vec2`), `Stepped<T>` — files: the same,
  `tests/step_clock/test_blend.cpp` — test: `alpha_in_unit_range`, `blend_lies_between`, `stepped_set_and_step` —
  covers FR-11
- [x] **T4.4** `blend` for `Color` and `Transform2D` — files: `engine/core/src/logic/blend_values.cpp`,
  `engine/core/CMakeLists.txt`, `tests/step_clock/test_blend_values.cpp` — test: `blend_color_rounds`,
  `blend_transform2d_rotation_short_way` — covers FR-11

## Stage 5 — the 3D forms

- [x] **T5.1** `approach`, `smooth`, `blend`, the feeds for `Vec3`/`Quat`/`Transform3D` — files:
  `engine/core/include/nnh/logic3d.hpp`, `engine/core/src/logic/blend3d.cpp`, `tests/logic3d/test_logic3d.cpp`,
  `tests/logic3d/test_blend3d.cpp` — test: `smooth_vec3_lands`, `approach_vec3_never_passes`,
  `blend_quat_short_way_unit_length`, `stepped_transform3d`, `checksum_feeds_vec3_and_quat` — covers FR-5, FR-7,
  FR-11
- [x] **T5.2** The compile check — files: `tests/compile/kit_without_3d.cpp`, `tests/CMakeLists.txt` — test: it
  builds with the tests — covers FR-5 (AC-5), III

## Stage 6 — the float mode and the watch

- [x] **T6.0** The contract and the three platforms — files: `engine/core/contract/nnh/platform/float_env.hpp`,
  `engine/platforms/shared/float_env_host.cpp`, `engine/platforms/pc/src/float_env_pc.cpp`,
  `engine/platforms/fake/src/float_env_fake.cpp`, `engine/platforms/fake/include/nnh/platform_fake.hpp`,
  `engine/platforms/3ds/src/float_env_3ds.cpp`, the platforms' `CMakeLists.txt`,
  `tests/platform_conformance/test_float_env.cpp` — test: `float_env_underflow_is_zero_when_flushing`,
  `float_env_subnormal_operand_reads_as_zero`, `float_env_restore`, `float_env_flags_are_taken_once` — covers
  FR-13 (AC-6)
- [x] **T6.1** `floats::FlushScope`, `flushing`, `flush_supported`; the test runner flushed by default; **the
  "after" half of AC-8** with the default on and with `NNH_SIM_SUBNORMALS=keep`, compared with T0.3's list; the
  report in plan.md; if anything differs, the default becomes `keep` and the list goes to the maintainer — files:
  `engine/core/include/nnh/floats.hpp`, `engine/core/src/floats/float_scope.cpp`, `tests/framework/test_main.cpp`,
  `tests/floats/test_flush_scope.cpp`, plan.md — test: `flush_scope_on_and_restored`, `flush_scope_nested`; the two
  runs — covers FR-14, FR-16 (AC-8)
- [x] **T6.2** The simulator applies the mode at `init` and restores it at `shutdown`; `NNH_SIM_SUBNORMALS` —
  files: `engine/platforms/pc/src/app_pc.cpp`, `float_env_pc.cpp`, a pc test — test:
  `simulator_flushes_by_default`, `simulator_keeps_when_asked` — covers FR-13
- [x] **T6.3** The watch: the per-frame count, the warning policy, paused ticks dropped, `take_subnormal`, the "no
  flush on this host" line; Release empties — files: `engine/core/src/floats/subnormal_watch.{hpp,cpp}`,
  `engine/core/src/app/app.cpp`, `floats.hpp`, `tests/floats/test_subnormal_watch.cpp` — test:
  `watch_counts_the_frame`, `watch_warns_once`, `watch_all_and_off`, `watch_ignores_paused_ticks`,
  `take_subnormal_since_last_call`; `pc-release`: the queries answer `{}`/false — covers FR-15
- [x] **T6.4** The property test of stage 3 with the flags, and every smoothing sequence under both modes — files:
  `tests/smooth/test_smooth_flags.cpp`, `tests/logic3d/` — test: `smooth_never_underflows_in_range` (100,000
  inputs), `smooth_same_bits_flushed_and_kept` — covers FR-6 (AC-3)

## Stage 7 — the example

- [x] **T7.1** `examples/determinism`: hashed stars, an object smoothed towards the touch point, slow motion on a
  button (world clock 3/10 driving a `TweenSet`, a second clock for the cursor), a hit-stop button, blended
  drawing, a sum line every 60 frames, a `live::watch` of the subnormal count — files: `examples/determinism/`
  (`main.cpp`, `determinism_scene.{hpp,cpp}`, `star_field.{hpp,cpp}`, `CMakeLists.txt`), `examples/CMakeLists.txt`
  — test: screenshots per `DETERMINISM_SHOT=stars|slow|hold` read back — covers FR-12 (AC-9)
- [x] **T7.2** The self-check and the bench (`DETERMINISM_DEMO=check|bench`): 100,000 mixed operations of the five
  tools folded into one golden; 1,000 × `next`, `smooth`, `add(float)` timed — files: `self_check.{hpp,cpp}`,
  `bench.cpp`, `tests/check.nnhs` — test: `nnh run determinism --pc --script
  examples/determinism/tests/check.nnhs` gives `nnh: PASS`; the golden recorded in plan.md and CLAUDE.md —
  covers FR-3 (AC-9, AC-10's PC side)
- [x] **T7.3** The subnormal walk and the probe (`DETERMINISM_DEMO=walk|probe`): a raw exponential smoother that
  walks into subnormals beside the same run with `smooth`; eight fixed operations logged as bit patterns — files:
  `subnormal_walk.cpp`, `fp_probe.{hpp,cpp}`, `tests/subnormals.nnhs`, `tests/probe.nnhs`, `tests/CMakeLists.txt`
  (ctest `determinism_subnormals`) — test: the ctest (the walk warns with its frame number, `expect-value
  subnormals == 0` holds for the `smooth` run); `scripts/check_release_strings.sh` on the Release builds —
  covers FR-15 (AC-7), Q2's probe
- [x] **T7.4** 3DS builds of the example (`3ds-dev`, `3ds-release`) without a warning; sizes recorded — files:
  plan.md — covers I, II

## Stage 8 — docs, Linux, review

- [x] **T8.1** API pages and header comments: `docs/api/random.md`, `checksum.md`, `smooth.md`, `step-clock.md`,
  `logic3d.md`, `floats.md` (each `Experimental in 1.x`) — covers VIII
- [x] **T8.2** `docs/guides/determinism.md` — covers FR-17
- [x] **T8.3** `docs/api/simulator.md` (the mode, `NNH_SIM_SUBNORMALS`, `NNH_SIM_SUBNORMAL_WARN`), `time.md` and
  the `FixedStep` comment (points to the step clock), `docs/architecture/platforms.md` and `foundation.md` (the
  contract area) — covers FR-13, Q9
- [x] **T8.4** Links to the guide from `transform.md`, `camera.md`, `collision.md`, `tween.md`, `math3d.md`,
  `particles.md` in place of their own subnormal notes — test: a grep for `guides/determinism.md` in the six —
  covers AC-11
- [x] **T8.5** `docs/api/stability.md` (six experimental rows and the "Experimental in 1.x" list), `CHANGELOG.md`
  (Unreleased: Experimental, and Changed for the simulator's default), `docs/REFERENCES.md`, `CLAUDE.md` (the
  layout paragraph and the build lines) — test: `python -I scripts/docs_tool.py check`
- [x] **T8.6** (`vm_check.sh fast` 2026-12-07, then `final` after the review: full ctest GCC 13, GCC 14 4215/0,
  32-bit 4215/0, ASan/UBSan 0 failures) Linux: `FUZZ="" scripts/vm_check.sh final` on VM 120 (GCC 13/14, 32-bit, clang ASan/UBSan), the
  example's check script there, and AC-8's two runs there — files: plan.md ("Stage 8 results") — covers FR-3,
  FR-16
- [x] **T8.7** One independent review (`nnh-reviewer`), fixes re-checked with `vm_check.sh fast` — done 2026-12-07
  ([review](../../docs/reviews/2026-12-07-spec-037.md)): no blocker; one important finding (the checksum folded
  integers by type size: `size_t`, `long`, plain `char` differed on the console) fixed test-first before the `final`
  pass, which re-checked it
- [x] **T8.8** `docs/ROADMAP.md`: the item checked as "implemented on the PC and Linux; **console checks
  pending**"; `specs/README.md`; spec, plan and tasks status → implemented (console checks pending)

## Stage 9 — console checks (done)

Each is one press of Y in the Homebrew Launcher; the verdict comes back to the PC.

- [x] **T9.1** `nnh run determinism --script examples/determinism/tests/check.nnhs` on the Old 3DS XL (a `3ds-dev`
  build): the sums equal the PC's (`A8298A1B`, `88874A74`, `3FA0352A`, `5114D01C`, self-check `56A3FAFD`), `nnh: PASS`; the bench lines against the targets (1,000 numbers < 0.1 ms, 1,000 `smooth`
  < 0.1 ms); budgets set from the run — covers AC-9, AC-10. **2026-12-08:** every sum and `56A3FAFD` matched; the
  bench failed the targets (`smooth1000` 0.32 ms, `checksum1000` 0.40 ms); budgets 0.12 / 0.40 / 0.50 / 0.08 ms
  accepted by the maintainer on 2026-12-09. **2026-12-09:** the run again with them: every sum, `56A3FAFD` and the four bench lines PASS (0.0962, 0.3205,
  0.3989, 0.0571 ms)
- [x] **T9.2** `nnh run determinism --script examples/determinism/tests/probe.nnhs`: the eight probe lines against
  the PC's. A line that differs goes into the guide's "outside the promise" list and plan.md's table; the script
  reports each line, pass or not — covers Q2 (done: PASS on 2026-12-09, after the 12-08 run showed the console's +0
  for a negative flushed result and the script was fixed to accept it)
- [x] **T9.3** After T9.1 and T9.2: statuses → "verified on 3DS", ROADMAP wording, the budgets on the API pages

## Part B (later)

Not built now; each needs something this night does not have.

- [x] **B0** Make flush the simulator's and the test runner's default (Q1): after the maintainer has seen the three
  unit tests that differ with the mode on (plan.md, "AC-8 report"); fix those tests, flip `kFlushByDefault` in
  `float_env_pc.cpp` and `tests/framework/float_mode.cpp`, the test `simulator_default_keeps_for_now` and the docs —
  done 2026-12-09, decided by the maintainer (the three tests under `nnh::floats::FlushScope{false}`, the test now
  `simulator_default_flushes`)
- [ ] **B5** Look into the subnormal `examples/hierarchy`'s bench meets in its reparenting phase (frame 1544 of its
  check script), and into `nnh` not exiting after an early script failure (plan.md, "Other findings")
- [ ] **B1** The flush mode on ARM64 hosts (`FPCR.FZ`) and a `nnh doctor` line for hosts without it — needs an
  ARM64 host to test on (Q8)
- [ ] **B2** The watch on the 3DS from FPSCR's cumulative flags — needs T9.2's answer on whether they can be read
  under flush-to-zero
- [ ] **B3** If T9.2 finds an edge the simulator can copy cheaply (the sign of a flushed zero), copy it
- [ ] **B4** Move the examples' private FNV-1a sums to `nnh::Checksum`, one example per commit, each golden shown
  unchanged (Q5)
