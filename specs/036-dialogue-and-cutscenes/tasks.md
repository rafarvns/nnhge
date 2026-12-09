# Tasks 036: Dialogue lines and cutscene presentation

Status: approved 2026-12-07 (with plan.md, under the maintainer's delegation); **part A implemented 2026-12-07, console and Linux checks passed, budgets set** (stages 0–7 done: reviewed, checked on the PC and Linux; stage 8 done on the Old 3DS XL 2026-12-08)
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/036-dialogue-and-cutscenes`. While developing,
run the module's tests (`nnh_tests text_window measure_lines ui_reveal_chars line_timing text_ring queue_ cinematic_
subtitle_ dialogue_`); the full suite at stage ends. Deviations found while building go into plan.md as "Stage N
refinements".

**Part A** = stages 0–7 (built now, on the PC and the Linux VM). **Stage 8** = the console checks (pending: the
maintainer only presses Y). **Part B** = later work, listed at the end.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; every earlier golden unchanged (`audio` speech `2611094F`, `determinism` `56A3FAFD`, `particles: PASS
C5EF1A84`, `camera: PASS 5201E6CF`, `queries: PASS 4ACAA177`, `prefabs: PASS 7BB7901E`, `hierarchy: PASS 23DB5C36`,
`pathfinding: PASS 1C0B5992`, `transitions: PASS BFE1D810`, `ui: PASS 30400DA6`, `live` `7A849F13`, localization
`21809981`, the models self-check `A3BF4EDF` and stereo `B3550D40`, the saves goldens, the platformer replay ctest);
`python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; the 3DS `hello` `.text` size (3ds-release) and `nm -C` of `pc-release` `hello` kept for comparison;
  `examples/text` and `examples/localization` screenshots kept as `build/logs/036-*-before.png` — covers FR-17

## Stage 1 — text drawn in part (D63)

- [x] **T1.1** Reveal and timing counts — files: `src/text/utf8.hpp`, `utf8.cpp`, `tests/text/test_utf8.cpp` —
  test: `reveal_chars_skip_cr_lf`, `timed_chars_skip_spaces_and_ideographic_space`, `counts_of_invalid_utf8_as_drawn`
  — covers FR-3, FR-11
- [x] **T1.2** `TextOptions::first_line/line_count/max_chars` and the window path — files: `include/nnh/gfx.hpp`,
  `src/text/text_window.hpp`, `text_window.cpp`, `text_draw.hpp`, `text_draw.cpp`, `src/gfx/draw_text.cpp`,
  `tests/text/test_text_window.cpp` — test: `window_lines_2_3_are_whole_text_lines_moved_up`,
  `window_ignores_max_lines_no_ellipsis`, `max_chars_every_k_is_prefix_of_whole`, `max_chars_with_window_page_of_k`,
  `max_chars_counts_dropped_break_spaces`, `whole_text_records_same_draws` (builtin, game font, CJK; centred
  alignment keeps the whole line's offset) — covers FR-9, FR-10, FR-11, FR-17
- [x] **T1.3** `gfx::measure_lines`, `measure_text` with a window — files: `include/nnh/gfx.hpp`,
  `src/text/text_measure.cpp`, `tests/text/test_measure_lines.cpp` — test: `lines_agree_with_measure_chars_rows`,
  `lines_first_char_counts_break_spaces`, `lines_count_beyond_capacity`, `measure_text_window_box` — covers FR-9
- [x] **T1.4** `Ui::set_reveal_chars` — files: `include/nnh/ui.hpp`, `src/ui/ui_reveal.cpp`,
  `tests/ui/test_ui_reveal_chars.cpp` — test: `label_reveal_chars_records_draw_text_quads` (every K, builtin and a
  game font), `set_reveal_unchanged` (the UI golden `30400DA6` stays) — covers FR-11
- [x] **T1.5** Stage end: the 3DS `hello` `.text` growth (≤ 32 B) and the text screenshots equal to T0.1's —
  files: plan.md ("Stage 1 results") — covers FR-17, III

## Stage 2 — the queue without voice

- [x] **T2.1** Pure timing and reveal — files: `src/dialogue/line_timing.hpp`, `line_timing.cpp`,
  `tests/dialogue/test_line_timing.cpp` — test: `explicit_wins_over_voice_and_text`,
  `voice_frames_plus_tail_90_20_is_110`, `text_base_plus_per_char_rounded_once`, `text_minimum_150`,
  `reveal_monotonic_whole_lead_before_end`, `reveal_same_sequence_twice`, `reveal_fixed_rate`,
  `reveal_short_line_whole_on_first_frame` — covers FR-3, FR-4 (AC-2)
- [x] **T2.2** `[P]` The text ring — files: `src/dialogue/text_ring.hpp`, `text_ring.cpp`,
  `tests/dialogue/test_text_ring.cpp` — test: `ring_fifo_frees_in_order`, `ring_wrap_starts_at_zero`,
  `ring_refuses_what_does_not_fit` — covers FR-1, X
- [x] **T2.3** `<nnh/dialogue.hpp>`, `DialogueQueue::create`, `say`, `cut`, `advance`, `clear`, `update`, queries —
  files: `include/nnh/dialogue.hpp`, `src/dialogue/queue_block.hpp`, `queue.cpp`, `queue_update.cpp`, core
  `CMakeLists.txt`, `tests/dialogue/test_queue.cpp`, `tests/CMakeLists.txt` — test: AC-1
  (`three_lines_with_breath`, `cut_on_frame_40_starts_at_once`, `full_queue_refuses_and_keeps`,
  `key_resolved_when_line_starts`, `two_queues_independent`, `copy_that_does_not_fit_is_refused`), AC-2
  (`advance_two_steps`, `advance_one_step_setting`, `breath_after_advanced_line`), `queries_change_at_once`,
  `refresh_resolves_again`, `misuse_asserts_or_is_ignored` — covers FR-1, FR-2, FR-3, FR-4, FR-5, FR-8 (queries)
- [x] **T2.4** Events — files: `src/dialogue/queue_update.cpp`, `tests/dialogue/test_queue_events.cpp` — test: AC-4
  (`scripted_conversation_matches_golden`: say ×3, advance, cut, clear → (frame, event, id, reason)),
  `events_carry_the_queue_tag`, `no_events_without_publish` — covers FR-8

## Stage 3 — voice, pause, scenes

- [x] **T3.1** The voice on a `SoundChannel`; a clip's frames from its sound slot — files:
  `src/dialogue/queue_voice.cpp`, `src/audio/audio_internal.hpp` (a read of a slot's frames and rate, if not there),
  `tests/dialogue/test_queue_voice.cpp` — test: AC-3 (`voice_plays_on_first_frame`, `voice_stops_on_cut_advance_clear`,
  `voice_pauses_with_queue`, `same_frames_without_audio_output`), `voice_group_volume_priority`,
  `no_clip_needs_no_sound` — covers FR-3, FR-6
- [x] **T3.2** Pause, the debug pause, scene binding — files: `src/dialogue/queue.cpp`, `queue_scene.cpp`,
  `tests/dialogue/test_queue_scene.cpp` — test: `paused_100_frames_keeps_elapsed`, `bound_advances_without_call`,
  `bound_empty_after_on_exit`, `dev_pause_holds_queue_and_voice` (spec 030's `live::pause()`) — covers FR-7

## Stage 4 — the cinematic mode

- [x] **T4.1** The blocker — files: `src/input/input_block.hpp`, `input_block.cpp`, `tests/input/test_input_block.cpp`
  — test: `cinematic_blocker_independent_of_game_and_transition` — covers FR-14
- [x] **T4.2** `cinematic::bar_rects` and `Cinematic::draw` — files: `src/dialogue/cinematic_bars.cpp`,
  `tests/dialogue/test_cinematic_bars.cpp` — test: `bars_at_0_half_1`, `bars_bottom_on_request`,
  `bars_layer_13_ignore_camera`, `inactive_draws_nothing` — covers FR-13
- [x] **T4.3** `begin`, `end`, `update`, controls, skip — files: `src/dialogue/cinematic.cpp`,
  `tests/dialogue/test_cinematic.cpp` — test: AC-6 (`game_reads_idle_controls_reach_mode`,
  `held_at_end_reads_released_until_released`, `hold_skip_one_event_at_n_none_at_n_minus_1`,
  `started_and_ended_once`), `advance_calls_the_queue`, `button_held_at_begin_counts_after_release`,
  `two_modes_one_blocker`; scripted presses reaching the mode: the ctest `dialogue_check_script_pc` (`tap A`, `tap
  START` in `check.nnhs`); after the review, `dev_panel_controls_do_not_reach_mode` — covers FR-14, FR-15, FR-16
- [x] **T4.4** Scene binding — files: `src/dialogue/cinematic_scene.cpp`, `tests/dialogue/test_cinematic.cpp` —
  test: `bound_mode_over_on_scene_exit_frame` (inactive, no bars, block lifted, ended published) — covers FR-16

## Stage 5 — the ready subtitle and the link check

- [x] **T5.1** `dialogue::draw_subtitle` — files: `src/dialogue/subtitle.cpp`, `tests/dialogue/test_subtitle.cpp` —
  test: `subtitle_page_of_last_visible` (each K compared with the same window drawn by `draw_text`),
  `subtitle_speaker_and_more_mark` — covers FR-12
- [x] **T5.2** No allocation — files: `tests/dialogue/test_dialogue_alloc.cpp` — test: `dialogue_makes_no_allocation`
  (600 frames: lines with and without voice, cuts, advances, a mode, the subtitle: 0 `operator new`, `nnh::mem`
  unchanged after `create`) — covers FR-17
- [x] **T5.3** The queue-only link check — files: `tests/link/dialogue_queue_only.cpp`,
  `cmake/nnh_symbol_check.cmake`, `tests/CMakeLists.txt` — test: ctest `dialogue_queue_only_links_no_drawing`
  (`pc-release`: no `Cinematic`, `draw_subtitle`, `draw_text_layout` or `bar_rects` symbol) — covers FR-17, AC-7

## Stage 6 — the example and its scripts

- [x] **T6.1** `examples/dialogue`: a radio conversation over a scrolling starfield (three voiced lines, one cut by an
  urgent line, a text-only line), a paged text in a small box through `draw_subtitle`, a cutscene with bars,
  advance and skip (the skip covered with spec 023's `cover`); voice clips made by `make_sounds.py` (tones and
  noise); `DIALOGUE_SHOT=radio|pages|cutscene`, `DIALOGUE_DEMO=check|bench`; log lines on each line start/end —
  files: `examples/dialogue/*`, `examples/CMakeLists.txt` — test: three screenshots read as PNGs — covers AC-7
- [x] **T6.2** The self-check (every visible count and event of a scripted run in one `nnh::Checksum`; the golden
  recorded here) — files: `examples/dialogue/self_check.*` — test: `DIALOGUE_DEMO=check` prints `dialogue: PASS
  <sum>`, the same twice — covers AC-7, FR-17
- [x] **T6.3** The scripts — files: `examples/dialogue/tests/check.nnhs` (lines by `expect` on their start lines, an
  advance tap ends one early, a skip tap ends the cutscene, the self-check sum), `examples/dialogue/tests/bench.nnhs`
  (the `"dialogue"` and `"cinematic"` scopes, the 60 Hz verdict over 600 frames) — test: both `nnh: PASS` with
  `--pc` (the bench reports; Debug is "not judged") — covers AC-8, AC-9

## Stage 7 — docs, Linux, review

- [x] **T7.1** Docs — files: `docs/api/dialogue.md` (new: queue, timing defaults, reveal unit, voice, events,
  cinematic mode, subtitle, costs with console numbers pending), `docs/api/text.md` (windows, `max_chars`,
  `measure_lines`), `docs/api/fonts.md`, `docs/api/ui.md` (`set_reveal_chars`), `docs/api/input.md` (the mode's
  block), `docs/guides/dialogue-and-cutscenes.md` (a line triggered once with a cooldown, "hold to confirm" with
  `held_frames`, a data-asset line type (Q8), a skip with `cover` (Q9)), `docs/api/stability.md` (`<nnh/dialogue.hpp>`
  experimental; the gfx and ui additions stable), `docs/architecture/decisions.md` (D62, D63 implemented),
  `CHANGELOG.md` (Unreleased), `CLAUDE.md`'s paragraph, `docs/ROADMAP.md` ("implemented, console checks pending"),
  `specs/README.md` — test: `python -I scripts/docs_tool.py check` — covers VIII, AC-10
- [x] **T7.2** One independent review (`nnh-reviewer`, against the branch's base) and the `final` Linux pass together
  (`scripts/vm_check.sh final`); fixes re-checked with `fast` — files: `docs/reviews/2026-12-07-spec-036.md`, plan.md
  ("Part A results") — covers X, the guards; the self-check golden equal on Linux (AC-7)
- [x] **T7.3** Status: spec, plan and tasks → "part A implemented, console checks pending" (done 2026-12-07, with the [review](../../docs/reviews/2026-12-07-spec-036.md): a 32-bit alignment blocker and the live panel's controls fixed, `queue_block_is_aligned_for_its_type`, `dev_panel_controls_do_not_reach_mode`)

## Stage 8 — console checks (done 2026-12-08)

- [x] **T8.1** `nnh run dialogue --script examples/dialogue/tests/check.nnhs` on the Old 3DS XL (Development): `nnh:
  PASS`, the self-check sum equal to the PC's — covers AC-7, AC-8 (done: `dialogue: PASS 30B775F9`)
- [x] **T8.2** `nnh run dialogue --script examples/dialogue/tests/bench.nnhs`: 60 Hz; `update` costs (< 0.02 ms
  targets, budgets set from the run, written into `docs/api/dialogue.md`); by eye and ear, yes or no: the subtitle
  keeps pace with the voice, the bars and the cut between lines look and sound right — covers AC-9 (done: 60 Hz PASS,
  2 late frames of 600; queue 0.0011 ms, cinematic 0.0017 ms, under the 0.02 ms targets kept as budgets; the yes/no by
  eye and ear is the maintainer's)

## Part B (later)

- **B1** With spec 041: the bars' stereo depth (an option; at the comfort limit's depth) — Q6
- **B2** With spec 039: `draw_subtitle` drawing finished lines from the text cache (the same `first_line`/
  `line_count` spelling, 039 FR-9)
