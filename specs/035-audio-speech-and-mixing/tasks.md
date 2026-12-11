# Tasks 035: Audio for speech and mixing

Status: approved 2026-12-07 (with plan.md, under the maintainer's delegation); part A stages 0-8 done 2026-12-07 (review and final Linux pass included): **implemented**; stage 9: T9.1 passed on the console (2026-12-09), T9.2 (the bench) pending
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/035-audio-speech-and-mixing`. While developing,
run the module's tests (`nnh_tests audio_ mix_ music_ ramp_ duck_ channel_ sound_facts_ voice_`); the full suite at
stage ends. Deviations found while building go into plan.md as "Stage N refinements".

**Part A** = stages 0–8 (built now, on the PC and the Linux VM). **Stage 9** = the console checks (pending: the
maintainer only presses Y). **Part B** = later work (FR-13 to FR-15), listed at the end.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; every earlier golden unchanged (`determinism` `56A3FAFD`, `particles: PASS C5EF1A84`, `camera: PASS
5201E6CF`, `queries: PASS 4ACAA177`, `prefabs: PASS 7BB7901E`, `hierarchy: PASS 23DB5C36`, `pathfinding: PASS
1C0B5992`, `transitions: PASS BFE1D810`, `ui: PASS 30400DA6`, `live` `7A849F13`, the models self-check `A3BF4EDF`
and stereo `B3550D40`, the saves and localization goldens, the platformer replay ctest); spec 008's and 031's audio
tests unchanged and green; `python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; the `examples/audio` screenshot (`NNH_EXIT_AFTER_FRAMES=60`) kept as `build/logs/035-audio-before.png`;
  `nm -C` of `pc-release` `hello` (no audio symbol beyond today's) — covers the guards, FR-12
- [x] **T0.2** Split `music.cpp`: the slot table, open, close and fill move unchanged to `music_slots.hpp/.cpp`;
  `music.cpp` keeps the public calls — files: `src/audio/music.cpp`, `music_slots.hpp`, `music_slots.cpp`, core
  `CMakeLists.txt` — test: every `music_` and `music_reload_` test green before and after, no test changed —
  covers VII

## Stage 1 — ramps and the group duck

- [x] **T1.1** `Ramp` and `frames_from_seconds` — files: `src/audio/ramp.hpp`, `tests/audio/test_ramp.cpp`,
  `tests/CMakeLists.txt` — test: `ramp_lands_exactly_on_its_last_frame`, `ramp_never_overshoots`,
  `ramp_zero_frames_is_at_target`, `frames_from_seconds_rounds_to_60hz`, `frames_from_seconds_clamps_an_hour` —
  covers FR-2, FR-4 (whole frames, Q7)
- [x] **T1.2** `DuckEnvelope` (idle, down, holding, up) — files: `src/audio/duck.hpp`, `duck.cpp`,
  `tests/audio/test_duck.cpp` — test: `duck_reaches_level_on_attack_frame`, `duck_release_hold_50_release_40_is_1_on_frame_90`,
  `duck_new_request_starts_from_current`, `duck_attack_goes_on_during_hold` — covers FR-2
- [x] **T1.3** Four groups (`Interface` appended) and the duck factor in `Mixer::params` — files:
  `include/nnh/audio.hpp`, `src/audio/mix.hpp`, `mix.cpp`, `tests/audio/test_mix.cpp`, `tests/audio/test_groups.cpp`
  — test: `mix_gain_is_voice_group_duck_master`, `groups_old_values_unchanged`, AC-4's
  `groups_effects_paused_interface_and_dialogue_play` — covers FR-1, FR-5
- [x] **T1.4** The frame step and the manual duck API (`duck`, `release_duck`, `duck_level`) — files:
  `src/audio/mix_frame.cpp`, `duck_api.cpp`, `audio.cpp`, `audio_internal.hpp`, `include/nnh/audio.hpp`,
  `tests/audio/test_duck.cpp` — test: AC-1 on the fake platform (`duck_reads_0_3_on_frame_12_and_volume_unchanged`,
  `duck_fake_gain_follows_every_frame`, `duck_moves_streamed_music`) — covers FR-1, FR-2

## Stage 2 — duck rules

- [x] **T2.1** The rule table in `Ducker`: `duck_while`, `stop_ducking`, sounding from the voices, lowest level wins
  — files: `src/audio/duck.hpp`, `duck.cpp`, `duck_api.cpp`, `mix_frame.cpp`, `tests/audio/test_duck_rules.cpp` —
  test: AC-2 (`rules_two_lines_30_frames_apart_never_raise_music`, `rules_back_to_1_hold_plus_release_after_the_last`,
  `rules_paused_voice_releases`), `rules_lowest_level_wins`, `rules_fifth_is_limit_reached`,
  `rules_same_pair_replaces`, `rules_same_group_is_invalid`, `rules_stop_ducking_releases` — covers FR-3

## Stage 3 — voice fades and position

- [x] **T3.1** `fade`, `fade_out`; fades wait while paused; quiet stop — files: `src/audio/voice_table.hpp`,
  `voice_fade.cpp`, `mix_frame.cpp`, `tests/audio/test_voice_fade.cpp` — test: `fade_reaches_target_in_frames`,
  `fade_out_stops_without_event`, `fade_waits_while_voice_or_group_paused`, `fade_stale_handle_does_nothing`,
  `fade_replaced_by_set_volume` — covers FR-4
- [x] **T3.2** Fades through a transition and the debug pause — files: `tests/audio/test_voice_fade.cpp` — test:
  AC-3 (`fade_out_runs_during_transition_out` with a spec 023 transition of 20 frames and no scene update;
  `fade_and_duck_hold_under_dev_pause_100_frames`) — covers FR-2, FR-4, Q11
- [x] **T3.3** `voice_position()` in the contract and three platforms; `audio::position` — files:
  `contract/nnh/platform/audio.hpp`, `engine/platforms/{pc,3ds,fake}/...`, `platform_fake.hpp`, `voice_fade.cpp`,
  `tests/audio/test_voice_position.cpp`, `tests/platform_conformance/` (the new function) — test:
  `position_from_platform`, `position_wraps_a_loop`, `position_silent_clock_with_pitch`, `position_stale_is_0` —
  covers FR-7

## Stage 4 — the channel

- [x] **T4.1** `SoundChannel` — files: `include/nnh/audio.hpp`, `src/audio/channel.cpp`, `tests/audio/test_channel.cpp`
  — test: AC-5 (`channel_three_plays_one_voice_one_event`, `channel_position_grows_and_holds_while_paused`,
  `channel_cut_fade_reaches_0_and_publishes_nothing`, `channel_cut_fade_voice_ending_is_quiet`,
  `channel_paused_starts_next_paused`, `channel_uses_its_group_and_priority`) — covers FR-6, FR-7

## Stage 5 — music from memory

- [x] **T5.1** The memory source of `MusicTrack`; `SoundSlot::pcm` and `loop_start` kept by `load_sound` — files:
  `src/audio/music_track.hpp`, `music_track.cpp`, `sounds.cpp`, `audio_internal.hpp`,
  `contract/nnh/platform/audio.hpp` (the `frames` lifetime), `tests/audio/test_music_track.cpp` — test:
  `track_memory_reads_and_loops_at_loop_point`, `track_memory_position_at`, `sound_keeps_loopstart_tag` — covers FR-8
- [x] **T5.2** `music::play(Sound)`, `music::crossfade(Sound)`; `test_music.cpp`'s bodies for both sources — files:
  `src/audio/music.cpp`, `music_slots.*`, `tests/audio/test_music.cpp`, `test_music_memory.cpp` — test: AC-6 (every
  body twice: `..._streamed` and `..._memory`; crossfade memory → streamed and streamed → memory); no file opened
  while it plays (the fake's `open_asset_streams`) — covers FR-8
- [x] **T5.3** `Sound::reset()` stops its music; a reloaded `Sound` goes on at the same sample — files:
  `sounds.cpp`, `sound_reload.cpp`, `music_slots.cpp`, `audio_internal.hpp` (`MusicHooks::sound_gone`,
  `sound_reloaded`), `tests/audio/test_music_memory.cpp`, `test_sound_reload.cpp` — test:
  `music_memory_reset_stops_without_event`, `music_memory_reload_goes_on_at_same_sample`,
  `music_memory_reload_shorter_goes_to_loop_point` — covers FR-8, Q10

## Stage 6 — facts and the limit

- [x] **T6.1** The facts reader and its fixtures — files: `src/audio/sound_facts.hpp`, `sound_facts.cpp`,
  `tests/audio/test_sound_facts.cpp`, `tests/data/audio/` (truncated, corrupted, big `LIST` chunk, Ogg with
  `LOOPSTART`, made by a script kept beside them) — test: `facts_equal_load_sound_for_every_fixture`,
  `facts_truncated_is_corrupted`, `facts_bad_crc_is_corrupted`, `facts_unknown_format_is_unsupported`,
  `facts_reads_a_bounded_part` (the byte source counts what it was asked for) — covers FR-9
- [x] **T6.2** `audio::sound_info` by path and by bytes; `kMaxSoundBytes` public; the `LimitReached` message — files:
  `include/nnh/audio.hpp`, `src/audio/sound_info.cpp`, `sounds.cpp`, `audio_internal.hpp`,
  `tests/audio/test_sound_facts.cpp`, `test_sounds.cpp` — test: `sound_info_path_and_bytes_agree`,
  `sound_info_without_init` (bytes form), `sound_info_without_audio_output`, `sound_info_fits`,
  `load_sound_limit_message_names_both_sizes` — covers FR-9, FR-10, FR-16
- [x] **T6.3** `[P]` The fuzz target — files: `tests/fuzz/fuzz_targets.cpp` (+ header), `tests/fuzz/libfuzzer_sound_facts.cpp`,
  `tests/CMakeLists.txt` — test: the mini-fuzz run in `nnh_tests`; libFuzzer 2 minutes on the VM (stage 8) —
  covers X, AC-7

## Stage 7 — silence, misuse, allocation, the example

- [x] **T7.1** Silence and misuse — files: `tests/audio/test_audio_misuse.cpp` (AC-1 to AC-5's bodies shared with
  the files above through small functions, run with `fake::set_audio_available(false)`) — test:
  `silent_ducks_fades_channels_work`, `clamps_level_and_target`, `negative_and_nan_time_assert_or_are_0` — covers FR-11
- [x] **T7.2** No allocation — files: `tests/audio/test_mixer_alloc.cpp` — test: `mixer_makes_no_allocation` (600
  frames of ducks, fades, rule changes, channel plays, music from memory: 0 `operator new`, `nnh::mem` unchanged) —
  covers FR-12
- [x] **T7.3** The example: the mixer page becomes a scene with no change of behaviour (the screenshot equals
  T0.1's); a speech page: a looping track from memory (`sound_info` shown first), an ambience loop on a voice, three
  lines on a `SoundChannel` played one after the other on `SoundFinished`, rules Dialogue → Music 0.3 and Dialogue →
  Effects 0.5, a pause that holds the channel, a transition to the mixer page that fades the loop out (`fade_out`)
  and the track (`music::stop(fade)`); touch or `AUDIO_DEMO=speech` opens it; log lines for the script — files:
  `examples/audio/main.cpp`, `mixer_scene.*`, `speech_scene.*`, `make_sounds.py`, `assets/speech/`,
  `assets/music/memory.ogg`, `assets/ambience/`, `CMakeLists.txt` — test: screenshots of both pages read as PNGs —
  covers AC-11
- [x] **T7.4** The scripts — files: `examples/audio/tests/speech.nnhs` (the duck values and channel states through
  log lines; `nnh: PASS` in the simulator), `examples/audio/tests/bench.nnhs` (`AUDIO_DEMO=bench`: the `"audio mix"`
  scope with three voices and both ducks moving, then streamed music per format: Ogg 32 kHz, WAV 32 kHz, Ogg 16 kHz,
  and from memory, each 600 frames with the 60 Hz verdict; the bench tracks are 6 s loops made by `make_sounds.py`)
  — test: both run with `--pc` (the bench reports, Debug is "not judged") — covers AC-11, AC-12, AC-13

## Stage 8 — docs, Linux, review

- [x] **T8.1** `docs/api/audio.md`: groups (Interface), ducking and rules, fades, the channel, position, music from
  memory, facts, the limit in bytes and in seconds at common rates, a "Costs" section (each number with its bench
  case and date; the console numbers pending); the stability page lists the experimental parts and `<nnh/audio.hpp>`
  becomes "stable with experimental parts"; `docs/architecture/decisions.md` (D60 implemented); `CHANGELOG.md`
  (Unreleased); `CLAUDE.md`'s audio paragraph; `docs/ROADMAP.md` ("implemented, console checks pending");
  `specs/README.md`; the hot-reload section of `docs/api/assets.md` (Q10) — test: `python -I scripts/docs_tool.py check`
  — covers VIII, AC-13
- [x] **T8.2** One independent review (`nnh-reviewer`, against the branch's base) and the `final` Linux pass
  together (`FUZZ="tests/fuzz_sound_facts" scripts/vm_check.sh final`); fixes re-checked with `fast` — files:
  `docs/reviews/2026-12-07-spec-035.md`, plan.md ("Part A results") — covers X, the guards. Done 2026-12-07: two
  important and two should-fix findings fixed test-first (`channel_paused_with_cut_fade_frees_the_replaced_voice`,
  `sound_reload_keeps_a_replaced_channel_voice_quiet`, `channel_negative_cut_fade_asserts_or_cuts`, `code_of` in the
  facts tests); four nits left for the maintainer

## Stage 9 — console checks (done)

- [x] **T9.1** `nnh run audio --script examples/audio/tests/speech.nnhs` on the Old 3DS XL (Development): `nnh: PASS`
  (2026-12-09; the pause held at 0.264 s, 10 ms after the call);
  by ear, yes or no: the duck is smooth, the cut between two lines does not click — covers AC-11, AC-12
- [x] **T9.2** `nnh run audio --script examples/audio/tests/bench.nnhs`: the 60 Hz verdict with the memory track,
  three voices and both ducks moving; the `"audio mix"` cost (< 0.05 ms target; the budget is set from it); the
  streamed costs per format and the memory each saves, written into `docs/api/audio.md` with the date — covers
  AC-12, AC-13. **Passed** on the Old 3DS XL (Development, 2026-12-09, with D75's read-ahead, commit `2ac6dd1f`):
  every case 0 display slots lost, `"audio mix"` 24.4 µs, memory music 64.7 µs, the streamed costs per format in
  `audio.md`'s "Costs". The earlier "1 frame of 600" in `mix` and `memory` was the first run's rule (any frame over
  17.5 ms counted, so normal jitter did); the bench now counts lost display slots by spec 038's `FrameMeter`

## Part B (later)

FR-13 to FR-15, with their own plan section, review and console run. Listed so nothing is lost:

- **B1** The `nnh_add_game()` keywords per folder or pattern (target rate, mono, maximum rate, compressed), named for
  review before they land (Q12: stable from their first release); `nnh-assetc audio` converts deterministically
  (the same bytes on Windows and Linux), keeps loop points at the same musical position, packs files at or below the
  target as they are — AC-9
- **B2** The build's report: one line per sound (rate, channel count, length, bytes, equal to `sound_info`'s
  numbers), a failure for a file over `kMaxSoundBytes` (`file: reason` with both sizes), a report for a file above
  its folder's maximum rate; the converter's paths under the WAV and Ogg fuzz targets — AC-8 (last sentence), AC-9
- **B3** DSP-ADPCM: the engine's encoder in `nnh-assetc` (zlib, from the format's public description, attributed in
  `docs/REFERENCES.md`), the `.nnhadpcm` container, core's decoder (pure, fuzzed), every platform decoding to
  16-bit at load (the safe path) — AC-10 on the fake platform
- **B4** The console spike `examples/audio/tests/adpcm.nnhs` (looping, pitch, pause and a long clip played natively
  by `ndsp`, judged by ear yes or no), then `sample_create_adpcm()` in the contract and the 3DS's native playback if
  it passes; the memory the example's speech takes, at most 0.3 of 16-bit — AC-10
- **B5** The streaming fix (FB-048) is **not** part B: it is a separate fix (Q6)
