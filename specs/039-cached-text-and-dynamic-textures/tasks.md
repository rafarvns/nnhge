# Tasks 039: Cheap static 2D: cached text and textures that change

Status: approved 2026-12-08 (with plan.md, under the maintainer's delegation); **part A implemented, console and Linux checks passed, budgets set** (stages 0-7 done: [reviewed](../../docs/reviews/2026-12-08-spec-039.md), Linux `final` passed; stage 8 done on the Old 3DS XL 2026-12-08/09); part B next
Spec: [spec.md](spec.md) · Plan: [plan.md](plan.md)

Each task is one or a few TDD loops (test first, then code). `[P]` = can be done in parallel with the previous task.
The work happens in the worktree `nnhge-wt-gaps` on the branch `feat/039-cached-text-and-dynamic-textures` (stacked
on spec 041's part A). While developing, run the module's tests (`nnh_tests text_cache texture_pixels draw_text
font`, and `nnh_tool_tests` for `nnh`); the full suite at stage ends. Deviations found while building go into
plan.md as "Stage N refinements".

**Part A** = stages 0–7 (built now, on the PC, the Linux VM and in the 3DS code). **Stage 8** = part A's console
checks (pending: the maintainer only presses Y). **Stage 9** = part B (UI labels, font roles, colour fonts), after
stage 8.

Guards at every stage end: `ctest` of `pc-debug` and `pc-release`; `3ds-release` and `3ds-dev` build without a
warning; every earlier golden unchanged (`ui: PASS 30400DA6`, localization `21809981`, `dialogue` `30B775F9`, models
`A3BF4EDF`, stereo `B3550D40`, presentation `02D1A0A8`, comfort `13D25C09`, `audio` speech `2611094F`, `determinism`
`56A3FAFD`, `particles: PASS C5EF1A84`, `camera: PASS 5201E6CF`, `queries: PASS 4ACAA177`, `prefabs: PASS 7BB7901E`,
`hierarchy: PASS 23DB5C36`, `pathfinding: PASS 1C0B5992`, `transitions: PASS BFE1D810`, `live` `7A849F13`, the saves
goldens, the platformer replay ctest, the `reload` check); `python -I scripts/docs_tool.py check`.

## Stage 0 — baseline

- [x] **T0.1** Record the baseline — files: plan.md ("Stage 0 results") — test: `ctest` pc-debug and pc-release
  green; `examples/text` and `examples/ui` screenshots and sums; the 3DS `text` and `hello` `.text` sizes
  (3ds-release) — covers FR-16

## Stage 1 — textures changed in code

- [x] **T1.1** Contract `texture_update`, `texture_read_alpha`; the fake platform's copies, update log and read —
  files: `contract/nnh/platform/video.hpp`, `engine/platforms/fake/src/texture_update_fake.cpp`, `platform_fake.hpp`,
  `tests/platform_fake/…` — test: `fake_update_writes_copy_with_pitch`, `fake_update_logs_rect`,
  `fake_read_alpha_returns_coverage` — covers FR-14 (AC-8)
- [x] **T1.2** `create_texture` (size rule, table, `made_in_code`, memory) — files: `include/nnh/texture_pixels.hpp`,
  `src/gfx/texture_pixels.cpp`, `texture_table.hpp/.cpp`, `tests/gfx/test_texture_pixels.cpp` — test:
  `create_16x16_passes_pixels`, `null_pixels_transparent`, `bad_size_invalid_argument` (12 × 16, 2048 × 8),
  `table_full_limit_reached`, `before_init_unsupported`, `counts_in_textures_tag` — covers FR-13 (AC-8)
- [x] **T1.3** `update_texture`, the checks, the stats — files: `texture_pixels.cpp`, `test_texture_pixels.cpp` —
  test: `update_4x4_passes_exact_pixels`, `pitch_honoured`, `outside_rect_asserts`, `loaded_texture_asserts`,
  `stale_handle_asserts`, `null_pixels_asserts`, `fractional_rect_asserts`, `release_does_nothing_on_misuse` (Release
  preset), `stats_count_pixels` — covers FR-14, FR-15 (AC-8)
- [x] **T1.4** The GPU wait between frames — files: `src/app/app.cpp` (+ internal header), `texture_pixels.cpp`,
  `test_texture_pixels.cpp` — test: `update_inside_frame_no_wait`, `update_between_frames_waits_once`,
  `update_before_first_frame_no_wait` (fake `finish_frames` counter) — covers FR-14
- [x] **T1.5** PC backend: update by rectangle, the 3D texel copy, the coverage copies and read — files:
  `engine/platforms/pc/src/texture_update_pc.cpp`, `texture_alpha_pc.cpp`, `texels3d_pc.cpp` — test:
  `tests/platform_conformance/…` (update then read back through `remote_capture` in the simulator conformance run),
  `examples/pixels` screenshot — covers FR-14
- [x] **T1.6** `[P]` 3DS backend: tiled writes (RGBA8, LA4), flush, LA4 read — files:
  `engine/platforms/3ds/src/texture_update_3ds.cpp` — test: builds without a warning; the conformance test on the
  console (stage 8) — covers FR-14

## Stage 2 — the pure parts of the cache

- [x] **T2.1** Span allocator — files: `src/text_cache/span_alloc.hpp/.cpp`, `tests/text_cache/test_span_alloc.cpp` —
  test: `first_fit`, `free_merges_neighbours`, `full_fails`, `seventeenth_gap_lost_and_counted`,
  `reuse_same_size` — covers FR-8
- [x] **T2.2** Strip packer (shelves, height classes, pages) — files: `strip_packer.hpp/.cpp`,
  `test_strip_packer.cpp` — test: `same_height_class_shares_shelf`, `new_shelf_when_room`, `next_page`,
  `fails_when_full`, `wider_than_page_fails`, `empty_shelf_reused_by_other_class` — covers FR-1, FR-7, FR-8
- [x] **T2.3** `[P]` Capacity replay — files: `capacity.hpp/.cpp`, `test_capacity.cpp` — test:
  `needed_pages_packs_all`, `replay_order_matches_packer`, `caps_at_16_pages` — covers FR-7
- [x] **T2.4** Line strips from the layout (built-in, game fonts, outline rectangles, ellipsis, replacement glyph,
  hollow box flag) — files: `line_strips.hpp/.cpp`, `test_line_strips.cpp` — test:
  `strip_is_union_of_draw_text_glyphs` (fake log, every font kind), `wrap_and_max_lines_same_lines`,
  `empty_line_no_strip`, `outline_strip_separate`, `box_flagged` — covers FR-2, FR-4
- [x] **T2.5** Composition and the overlap mask — files: `compose.hpp/.cpp`, `test_compose.cpp` — test:
  `builtin_glyph_bits_exact`, `font_texels_kept`, `overlap_rounds_to_17ths`, `overlap_mask_empty_for_builtin`,
  `overlap_mask_marks_kerned_pair` — covers FR-4, FR-10

## Stage 3 — the cache

- [x] **T3.1** The block, `create`, destroy, move, pages through `texture_from_page`, stats — files:
  `include/nnh/text_cache.hpp`, `src/text_cache/cache_block.hpp`, `cache_create.cpp`, `engine/core/CMakeLists.txt`,
  `tests/text_cache/test_text_cache.cpp` — test: `bad_desc_invalid_argument`, `one_block_and_pages`,
  `pages_are_alpha_textures`, `memory_tag_text_cache`, `destroy_releases_pages` — covers FR-1, FR-10 (AC-6)
- [x] **T3.2** `add` (copy, borrow, key), compose and upload, the GPU wait — files: `cache_entries.cpp`,
  `test_text_cache.cpp` — test: `add_copy_composes_once`, `add_borrow_keeps_pointer`, `add_key_resolves`,
  `records_full_asserts`, `text_bytes_full_asserts`, `add_between_frames_waits` — covers FR-1, FR-2
- [x] **T3.3** `draw`: lines, layers, alignment, window, fallback draw, frame counts — files: `cache_draw.cpp`,
  `tests/text_cache/test_cache_draw.cpp` — test: `three_lines_94_chars_3_quads`, `positions_equal_glyph_line_origins`,
  `align_layer_camera_as_draw_text`, `shadow_two_quads_outline_three`, `window_lines_3_4_two_quads_at_line_0`,
  `max_chars_draws_glyphs`, `shape_mismatch_asserts`, `stale_draws_nothing_and_asserts`, `stats_quads_and_glyphs` —
  covers FR-3, FR-8, FR-9, FR-11 (AC-1, AC-5, AC-6)
- [x] **T3.4** Fallbacks and the FR-7 log — files: `cache_entries.cpp`, `cache_follow.cpp`, `test_text_cache.cpp` —
  test: `too_small_every_text_drawn`, `fallback_count_matches`, `one_log_line_next_frame`,
  `logged_capacities_leave_no_fallback`, `colour_font_falls_back`, `box_at_scale_2_falls_back` — covers FR-7 (AC-4)
- [x] **T3.5** `set`, `refresh`, `release`, `clear`, quarantine — files: `cache_entries.cpp`, `test_text_cache.cpp` —
  test: `set_in_place_when_fits`, `set_moves_when_not`, `refresh_borrowed_only_when_told`, `release_reuses_next_frame`,
  `release_not_reused_same_frame`, `clear_stales_handles` — covers FR-6, FR-8 (AC-4)
- [x] **T3.6** Following keys and fonts: the core text counter, `text_changed`, stale fonts — files:
  `src/text/text_epoch.hpp/.cpp`, `loc_switch.cpp`, `loc_reload.cpp`, `font_reload.cpp`, `cache_follow.cpp`,
  `tests/text_cache/test_cache_follow.cpp` — test: `language_switch_redraws_keyed_next_frame`,
  `string_reload_redraws_keyed`, `font_reload_redraws_font_entries`, `borrowed_unchanged_until_refresh`,
  `released_font_draws_like_draw_text` — covers FR-6 (AC-3)
- [x] **T3.7** `bind`/`unbind` (D30), two caches, allocation counter — files: `cache_scene.cpp`,
  `test_text_cache.cpp` — test: `bound_cache_empty_after_on_exit`, `other_cache_keeps_entries`,
  `two_caches_two_entries`, `no_allocation_600_frames` — covers FR-1, FR-16 (AC-12)

## Stage 4 — pixels

- [x] **T4.1** The test-side 2D compositor and the case table — files: `tests/text_cache/raster2d_fixture.hpp`,
  `test_cache_pixels.cpp` — test: `builtin_table_identical` (scales 1–4, shadow, three alignments, wrapped,
  `ignore_camera`, camera zoom 1), `font_table_equal_outside_mask` (fixture font, BMFont, CJK, outline),
  `two_colours_and_half_alpha_equal_draw_text`, `zoom_2_reported` — covers FR-4, FR-5 (AC-2)
- [x] **T4.2** `nnh`: `expect-same-picture A B` — files: `tools/nnh/src/remote/script_parser.cpp`, `script.hpp`,
  `script_runner*.cpp`, `tools/nnh/tests/…` — test: `parses_two_names`, `refuses_unknown_shot`,
  `equal_pictures_pass`, `one_pixel_differs_fails_with_position` — covers FR-4 (AC-2)

## Stage 5 — examples

- [x] **T5.1** `examples/text` cached mode: the case table by glyphs and cached on alternate frames, the HUD (~200
  static + 20 changing characters), `TEXT_DEMO=cached|cached_bench`, a self-check sum — files: `examples/text/…`,
  `tests/cached.nnhs`, `tests/cached_bench.nnhs` — test: `cached.nnhs` PASS in the simulator (two `expect-same-picture`
  of a glyph frame and a cached frame over the whole table, the sum); screenshots read back — covers FR-4, FR-11 (AC-2, AC-9)
- [x] **T5.2** `examples/pixels` (new): an 8 × 8 twinkle changed every frame, a 64 × 64 minimap on a timer, the
  3D material probe page, `PIXELS_DEMO=showcase|check|bench` — files: `examples/pixels/…`, `examples/CMakeLists.txt`,
  `tests/check.nnhs`, `tests/bench.nnhs` — test: `check.nnhs` PASS in the simulator (the frame shows the update in a
  draw recorded before it and on the probe) — covers FR-13, FR-14 (AC-8, AC-9)
- [x] **T5.3** FR-16: a program using neither links neither — files: `tests/CMakeLists.txt` (an `nm` ctest as
  `dialogue_queue_only_links_no_drawing`) — test: `hello` has no `text_cache` or `texture_update` symbol; `text`,
  `sprites`, `ui` goldens unchanged — covers FR-16 (AC-12)

## Stage 6 — docs

- [x] **T6.1** `docs/api/text-cache.md` (new), sections in `text.md`, `fonts.md`, `texture.md` ("Changing pixels"),
  `gfx.md`, `memory.md`, the testing guide (`expect-same-picture`), `docs/api/README.md`; header comments; the rule
  of thumb (cache what stays, glyphs for what changes every frame); measured costs "pending the console" with
  their bench cases — covers AC-11
- [x] **T6.2** `docs/api/stability.md` (two experimental headers; the script line stable from its release),
  `CHANGELOG.md` (Unreleased), `docs/ROADMAP.md` (implemented, **console checks pending**), CLAUDE.md's module
  paragraph and commands, `specs/README.md` — covers AC-11

## Stage 7 — review and Linux

- [x] **T7.1** One independent review (`nnh-reviewer`) and `scripts/vm_check.sh final` together; fixes re-checked
  with `fast`; findings into `docs/reviews/` — covers all

## Stage 8 — console checks (done 2026-12-08/09)

- [x] **T8.1** `examples/text` `cached.nnhs` on the Old 3DS XL: every case `expect-same-picture` PASS, the sum equal
  to the PC's — covers FR-4 (AC-2) — done 2026-12-08: PASS, sum `E3F6CE03`
- [x] **T8.2** `examples/text` `cached_bench.nnhs`: glyph vs cached HUD frame time (≥ 1 ms gain), caching 200
  characters, 60 Hz — covers AC-10 — done 2026-12-09: gain 1.9727 ms a frame (PASS), caching 200 characters
  3.767 ms, 4 late frames of 600 (all on the glyphs side)
- [x] **T8.3** `examples/pixels` `check.nnhs` and `bench.nnhs` (the **Q9 spike**): the update in frame N's picture,
  the cost per pixel (8 × 8 every frame, 64 × 64 once), the flush; numbers and dates into the docs — covers FR-14,
  Q9 (AC-8, AC-10) — done 2026-12-08: `pixels: PASS FBD3587B`, late = reference; 8 × 8 0.0983 ms, 64 × 64
  0.3854 ms, 94.1 ns a pixel, 60 Hz

## Stage 9 — part B (after stage 8)

- [ ] **T9.1** UI labels through a cache (`Ui::set_text_cache`), `examples/ui` equal screenshots and `30400DA6` —
  covers FR-12 (AC-7)
- [ ] **T9.2** Font roles for keyed entries (`TextCacheDesc::font_resolver`) — covers FR-6
- [ ] **T9.3** Pre-coloured fonts in RGBA pages — covers FR-10
- [ ] **T9.4** Spec, plan and tasks status → implemented; ROADMAP
