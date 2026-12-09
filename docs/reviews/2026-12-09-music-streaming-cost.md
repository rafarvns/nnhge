# Streamed music cost on the Old 3DS: diagnosis and plan (2026-12-09)

Scope: why streaming music from the romfs misses frames on an Old 3DS XL (Development build), and how to fix it.
Branch `feat/042-3d-motion-and-collision`. No code was changed for this review.

## The measurement

`examples/audio` bench (`tests/bench.nnhs`), console log `build/logs/audio-20261208-175816.txt:10-18`, 600 frames per
case, a frame "missed" when its delta is over 17.5 ms (`examples/audio/bench_scene.cpp:21`); `music` is the average of
the `audio music` profile scope in µs (`bench_scene.cpp:27-34`, `:100-107`):

| case | avg ms | worst ms | missed | music scope avg |
|------|-------:|---------:|-------:|----------------:|
| mix only | 16.71 | 17.61 | 1 | 0.05 ms |
| stream Ogg 32 kHz stereo (`music/calm`, 152 KB, 10.7 s, `LOOPSTART=68571`) | 19.56 | 104.23 | 110 | 3.08 ms |
| stream WAV 32 kHz stereo 16-bit (`bench/wav32k`, 750 KB, 6 s) | 27.59 | 86.87 | 130 | 12.75 ms |
| stream Ogg 16 kHz stereo (`bench/ogg16k`, 38 KB, 6 s, no loop tag) | 18.06 | 66.72 | 61 | 1.32 ms |
| music from memory | 16.71 | 17.47 | 0 | 0.06 ms |

(File facts measured from the assets: rate, channels, length from the Ogg headers and last granule; the WAV header.)

## 1. How a streamed track is fed today (known from the code)

- **One thread, once per frame.** `nnh::frame()` calls `audio_frame()` (`engine/core/src/app/app.cpp:190`), which calls
  music's frame hook (`engine/core/src/audio/audio.cpp:110`) → `music_frame()` (`engine/core/src/audio/music_slots.cpp:205-227`),
  which opens the `audio music` scope (`:208`) and calls `fill(i)` for each active slot (`:220`). There are no threads
  anywhere in the 3DS platform (no `threadCreate`, `APT_SetAppCpuTimeLimit`, `ndspSetCallback` in `engine/platforms/3ds/`).
- **Buffers.** 2 streams × 4 buffers × 4096 frames (`engine/core/contract/nnh/platform/audio.hpp:64-67`): 128 ms per
  buffer at 32 kHz, ~512 ms queued. They are linear memory allocated once (`engine/platforms/3ds/src/audio_3ds.cpp:61`,
  `:73-77`), played on ndsp channels 22/23 (`:18`, `:151`).
- **When a refill happens: in bursts.** `stream_buffer()` hands out a buffer only when it is neither queued nor playing
  (`audio_3ds.cpp:154-165`); `fill()` loops while one is free and fills each **whole** buffer in one go
  (`music_slots.cpp:56-74`). So nothing happens for ~7–8 frames, then one frame decodes/reads 4096 frames (more if a
  previous stall let two buffers drain). `music::play()` fills all four at once (`music_slots.cpp:86`).
- **Who reads the file.** Core, synchronously, through `ByteSource::read_at` = `read_asset()` (`music_slots.cpp:26-29`)
  → `platform::asset_read_at()` (contract `engine/core/contract/nnh/platform/assets.hpp:35-37`). Development builds open
  through the reload ops (`music_slots.cpp:97-102` → `engine/core/src/reload/reload_assets.cpp:98-109`), which on the 3DS
  is plain `asset_open` (`engine/platforms/3ds/src/reload_3ds.cpp:22`). The 3DS implementation is **newlib stdio on
  libctru's romfs device**: `fopen("romfs:/…")` (`assets_3ds.cpp:59-66`), and **every** read is `fseek(SEEK_SET)` +
  `fread` (`assets_3ds.cpp:68-74`). No `setvbuf` anywhere in the engine, so the FILE gets newlib's default buffer
  (`BUFSIZ` is 1024 in devkitARM's `stdio.h:129`, or the device's `st_blksize`). The romfs lives inside the `.3dsx`
  on the SD card.
- **WAV chunking.** `WavStream::read` copies through a 4 KB member buffer (`engine/core/src/audio/wav_stream.hpp:31`):
  one `read_exact` per 1024 stereo frames (`wav_stream.cpp:25-38`), i.e. **4 fseek+fread of 4 KB per 16 KB stream
  buffer**, then converts byte by byte (`wav_stream.cpp:35` → `sound_decode.cpp:12-15`).
- **Ogg chunking.** `OggDecoder` keeps a 16 KB input window (`ogg_reader.hpp:27`, `:84`); when stb_vorbis needs more,
  `fill_input()` memmoves the tail and reads up to the free room in **one** `read_exact` (`ogg_reader.cpp:106-120`,
  called from `decode_packet()` `:130-138`). At 14 KB/s that is one ~14–16 KB read about every second. Decoding is
  stb_vorbis push-data, float, into the 4096-frame buffer in one call chain (`ogg_reader.cpp:150-171`).
- **Loops.** `MusicTrack::read` seeks to the loop start when the source runs dry (`music_track.cpp:101-119`).
  Ogg seek (`ogg_seek.cpp:52-81`): the first time, `find_page_before` walks every page from the first audio page with
  **two small reads per page** (27 B header, then the segment table: `ogg_seek.cpp:19`, `ogg_pages.cpp:47-61`); the result
  is cached (`ogg_seek.cpp:12-15`). It then refills the 16 KB window and decodes/skips up to the target. A loop to frame 0
  (no tag) falls to `start_decoder()` (`ogg_seek.cpp:78`), which **re-opens stb_vorbis** (re-parses the setup header,
  codebooks) and re-reads 16 KB (`ogg_reader.cpp:78-104`).
- **Opening.** `music::play` on an Ogg scans the file end backwards with CRC checks (`ogg_reader.cpp:46`,
  `ogg_pages.cpp:80-101`), opens stb_vorbis and fills four buffers, all in the calling frame. The bench does not time this
  (its first two frames are skipped, `bench_scene.cpp:100`).

## 2. Why ~100 ms: what the numbers say

Derived from the table (wall time = avg × 598 frames; audio played = wall time × rate):

- **WAV is pure I/O.** 12.75 ms × 598 = 7.6 s of music scope in 16.5 s of wall time → 129 buffers of 16 KB →
  **~59 ms per 16 KB buffer, ~3.6 ms per KB (~280 KB/s)**. The stream barely keeps ahead of playback (46 % of wall time
  reading). Worst frame 87 ms ≈ one buffer's reads + a normal frame. The byte conversion is a ~16 KB loop: negligible.
- **Ogg 32 kHz: decode bursts plus reads.** 3.08 ms × 598 = 1.84 s in 11.7 s. Bytes read ≈ 11.7 s × 14.2 KB/s ≈ 166 KB
  → at 3.6 ms/KB ≈ 0.6 s; leaves **~1.24 s decode ≈ 10.6 % of one core for 32 kHz stereo**, i.e. **~13–14 ms per
  4096-frame buffer, all in one frame**, about every 6.5 frames → ~90 bursts → most of the 110 misses. An independent
  upper bound agrees: loading `music/memory` (147 KB read + 12 s decoded in one frame) took 1.64 s
  (log `:5-7`), so decode ≤ 0.137 s per second of audio.
- **Ogg 16 kHz:** half the decode per frame, fewer bytes → 61 misses.

So the refill design has two separate costs, both landing in a single frame: **(a) file reads that are ~20–30× slower
than the SD card should be**, and **(b) decoding a whole 128 ms buffer at once**. Neither is a bug in the decoder.

### Hypotheses (not proven by the code) and the one measurement that settles each

| # | Hypothesis | Confirming measurement (console) |
|---|------------|----------------------------------|
| H1 | The slow reads come from **newlib's small FILE buffer**: a buffered `fread` of 4–16 KB is served by ~1 KB (or `st_blksize`) refills, each one `FSFILE_Read` IPC to the SD with ~ms latency; the `fseek` before every read (`assets_3ds.cpp:71`) also drops the buffer. | Time one `nnh::assets::load("bench/wav32k.wav")` (750 KB, a single `fread`, `assets_3ds.cpp:54`). ~2.5–3 s ⇒ the cost is inside `fread` (H1). Then the same with `setvbuf(file, nullptr, _IONBF, 0)` after `fopen`: ≪ 0.5 s confirms it. |
| H2 | Alternatively the SD/FS path itself is that slow for this file (fragmentation, unaligned romfs offsets). | The unbuffered 750 KB read above still ≥ 2 s ⇒ H2; then only hiding the latency (thread) or reading fewer bytes (preload, ADPCM) helps. |
| H3 | Ogg 32k's **104 ms worst** is the first loop (`LOOPSTART=68571`, reached ~10.7 s into the 11.7 s case): ~8 pages × 2 tiny reads in `find_page_before` + a 16 KB refill + skip-decoding. | Log the frame number of the worst frame and the frame where `MusicTrack` loops (or a `profile` scope "audio seek"): they coincide. |
| H4 | Ogg 16k's **67 ms worst** is its loop to 0: `start_decoder()` re-parses the setup header and re-reads 16 KB. | Same: a scope around `start_decoder()` on the loop path; expect tens of ms. |
| H5 | The ~13 ms per-buffer decode burst alone misses a frame (the bench frame has little headroom: mix case avg 16.71 ms is vsync-bound, so idle time is unknown). | Bench case "Ogg 32k preloaded" (step 4 below): with reads gone, misses ≈ buffers decoded ⇒ confirmed. |

### Results of steps 1 and 2 (console, 2026-12-09, Old 3DS XL, Development, branch `fix/music-streaming`)

Step 1 added the scopes "audio read", "audio decode" (a whole buffer, reads and seeks included) and "audio seek", the
`audio parts:` line per case and the `audio io:` line. Step 2 made `asset_open` unbuffered (`setvbuf(_IONBF)`).
Per case: read avg/worst ms per frame, seek worst ms (frame), worst frame ms.

| case | before step 2 | after step 2 |
|------|---------------|--------------|
| io: 750 KB in one `assets::load` | 78.3 ms | 78.7 ms |
| stream wav 32k | read 12.77/67.68, worst 85.6, missed 131 | read 3.17/24.91, worst 42.2, missed 90 |
| stream ogg 32k | read 0.38/56.65, seek 75.1 (f524 = worst), worst 106.9, missed 111 | read 0.21/46.63, seek 65.0 (f530 = worst), worst 96.9, missed 113 |
| stream ogg 16k | read 0.14/19.32, seek 31.9 (f283 = worst), worst 66.9, missed 59 | read 0.08/11.15, seek 26.4 (f285 = worst), worst 61.3, missed 59 |

- **H1 holds, H2 does not**: one large read runs at ~9.6 MB/s, so the card is fast.
- **What costs is the number of read calls: ~6 ms each, whatever the size** (four 4 KB reads per WAV buffer = 25 ms).
  Step 3 (one read per buffer, no page-by-page scan at the loop) is the next fix.
- **H3 and H4 hold**: each Ogg case's worst frame is its loop seek.
- Decode alone (Ogg 32k: decode − read) is ~2.6 ms a frame on average, in ~13 ms bursts: step 4 still applies.

### Steps 3–5 (done on PC, 2026-12-09, branch `fix/music-streaming`; decision D74)

- **Step 3 (reads).** `WavStream::read` reads straight into the stream buffer: one read per buffer (two when a buffer
  crosses the loop point), 8-bit samples (or any, on a big-endian host) converted in place. The Ogg page search reads 16 KB windows
  instead of two small reads per page, `MusicTrack::open` finds the loop point's page at load time
  (`OggDecoder::prepare_seek`), and a seek to frame 0 rewinds stb_vorbis (`nnh_stb_vorbis_rewind_pushdata` in the
  engine-owned `engine/core/src/audio/stb_vorbis_unit.c`, which includes the unmodified vendored `stb_vorbis.c`) instead of
  re-opening it. Tests: `wav_stream_reads_a_stream_buffer_in_one_read`, `wav_stream_reads_8_bit_samples_in_one_read_too`,
  `track_ogg_loop_seeks_scan_no_pages_after_open` (one read per loop), `ogg_page_search_reads_whole_windows_not_page_headers`,
  `ogg_page_header_cut_by_the_window_needs_more_bytes`,
  `ogg_prepared_seek_reads_no_page_header`, `ogg_seek_to_the_start_reads_no_header_again` (sample-exact after two
  rewinds); `ogg_seek_reads_from_the_page_not_from_the_start` now bounds the bytes at 1.5× the file (the search reads
  the file once, in windows: fewer calls, more bytes).
- **Step 4 (decode budget, option C).** `music_fill.cpp`: at most one platform buffer in progress per slot; per frame
  an Ogg track decodes `ceil(rate / 60 × 1.25)` frames (667 at 32 kHz), or finishes buffers whole while fewer than 1.5
  buffers are queued; `play()` and a hot-reload reopen fill whole; WAV and memory tracks fill whole buffers. Option F as
  the bench aid: `music::Options::preload` (experimental) reads the whole file at `play()`. Tests:
  `stream_budget_is_a_quarter_more_than_one_frame_of_audio`, `stream_is_low_under_one_and_a_half_buffers`,
  `music_ogg_decodes_at_most_its_budget_per_frame` (position exact every frame, never starved, three loops),
  `music_ogg_finishes_whole_buffers_when_the_queue_runs_low`, `music_finished_lands_on_the_frame_its_last_sample_plays`
  (frame 60, as before the change), `music_wav_reads_whole_buffers_without_a_budget`,
  `music_read_error_still_queues_the_frames_decoded_before_it`,
  `music_reload_with_a_buffer_in_progress_goes_on_sample_exact`, `music_preloaded_track_reads_no_file_while_it_plays`,
  `music_preloaded_track_plays_on_across_its_loop`, `music_reload_of_a_preloaded_track_preloads_the_new_file`.
- **Step 5 (judged).** The bench has a sixth case, `stream ogg 32k preloaded`, and judges every case in Development
  builds: 0 missed frames for `mix`/`memory`, ≤ 1 per 600 for the streamed ones, and the `audio music` worst frame
  ≤ 4 ms at 32 kHz stereo (targets of step 4, **to be confirmed by the console run**; a case over its target logs
  `audio target:`).

PC simulator (pc-debug, not judged; the PC doesn't model the 3DS's costs), `audio parts` music worst / decode avg:

| case | before (music worst / decode avg ms) | after |
|------|--------------------------------------|-------|
| stream ogg 32k | 2.13 / 0.15 | 0.73 / 0.14 |
| stream ogg 32k preloaded | (new) | 0.74 / 0.14 |
| stream wav 32k | 0.31 / 0.02 | 0.11 / 0.01 |
| stream ogg 16k | 1.94 / 0.07 (seek 1.09) | 0.32 / 0.08 (seek 0.07) |

The missed-frame counts on the PC (0–3 per 600, in mix and memory too) are Windows scheduling, not music: the music
scope's worst frame stays under 1 ms. The audio self-check (`speech.nnhs`, `2611094F`) is unchanged. Mutation testing:
20 mutants on the new logic, 18 killed by the module's tests; the 2 survivors are equivalent on the fixtures
(dropping `first_decode = TRUE` from the rewind: their first packets discard nothing; one extra read at a truncated
file's end in the page search).

#### Review fixes (2026-12-09, same branch)

- **The loop seek's decoding is budgeted.** `OggDecoder::seek_later()` finds the page (cached) and restarts there;
  the reads that follow decode to the loop point and drop what comes before it under the frame's work budget
  (`MusicTrack::read(out, n, work)`, `fill` passes the budget; a read decodes packets only while its work is above 0).
  `seek()` is `seek_later()` plus an unlimited settle; `seek(0)` rewinds before any page search. Finding: the skip is
  up to two pages (the fake test's file: ~12 200 frames, 12 864 decoded in the loop frame before), more than the
  budget's quarter of headroom absorbs, so the queue reaches the low mark at each loop and D74's low rule finishes
  the rest whole: the loop frame's decoding halves (≤ 6 144 frames: one buffer and the rest of the skip), it isn't
  bounded by the budget. Bounding it too needs either a larger queue or step 6. Test
  `music_ogg_loop_seek_spreads_its_skip_over_frames` asserts the budget plus one packet on every frame whose queue
  wasn't low, ≤ 6 144 on the others, never starved, position exact.
- **`play()`/`crossfade()` queue three buffers, not four** (`Fill::Start`, compressed tracks): one 13 ms decode less
  at the call. Two were tried first: the first refill then always finds the queue low (the buffer in progress needs
  ~6 frames of budget while 2 048 frames of margin last ~4), so a whole buffer lands in one frame right after the
  start; with three it never does (`music_ogg_play_and_crossfade_queue_all_buffers_but_one`). Bisecting the loop page
  search by granule was not done: for the bench's tracks the loop page is two windows from the first audio page, so a
  bisection (3–4 window reads) would read more; it's documented instead, with what `play()` reads, in
  [audio.md](../api/audio.md#music) and the `music::Options` comment.
- **Reads.** `ogg_last_granule` parses the last page and checks its CRC in the window it read (one read for these
  files, no small reads). The page scan is a free function, `find_ogg_page_before`, tested with windows of 282 to 3 000
  bytes (headers cut at every place) and a header cut by the file's end; it no longer returns at once when asked to
  scan from offset 0 (the decoder never did: it starts after the headers).
- **stb_vorbis.** `stb_vorbis_unit.c` moved to `engine/core/src/audio/` (the vendored folder holds upstream files only);
  the README's update steps say to re-check `nnh_stb_vorbis_rewind_pushdata()` against `vorbis_init()`,
  `start_decoder()` and `stb_vorbis_flush_pushdata()`. New fixtures: `long_then_short.ogg` (first block long, next
  short: stb_vorbis defers part of its start discard; kills the `first_decode` mutant that survived before) and
  `sweep_mono_22k_shared.ogg` (first audio packet on the setup header's page: the rewind falls back to a new setup).
- **Contract.** `audio_stream_buffer_stays_core_s_until_it_is_submitted` (conformance, fake and PC; there is no 3DS
  conformance runner): a buffer held across `stream_queued`/`stream_update`/`stream_pause`, then submitted; a stream
  stopped with a buffer held, started again.
- **More tests.** `test_ogg_seek.cpp` (work per read, a seek back while a later one is pending, seek(0) after a failed
  read, no page search for seek(0)), `test_music_in_progress.cpp` (crossfades with both slots holding a partial
  buffer, a third crossfade; pause and stop with a buffer in progress, then play; preload without memory and with a
  failing read: `play()` fails, the current track plays on, the `audio` tag returns to where it was; the fake platform
  gained `fail_next_asset_reads`), `wav_stream_reads_8_bit_mono_in_one_read`,
  `track_8_bit_wav_read_across_its_loop_point_converts_both_reads`. The `ogg` fuzz target prepares the loop page, reads
  under a work budget after a `seek_later`, and seeks to 0 after a failed read.
- **Bench.** A streamed case runs on until its track has looped once (at most 3× its frames; it fails if it never
  loops) and is judged on the `audio seek` worst frame (≤ 5 ms); the Ogg cases' `audio music` worst ≤ 4 ms (16 kHz
  too), the WAV case's reported only, pending step 6. PC (pc-debug), `audio parts` music worst / decode avg / seek
  worst, and the loop frame (now on the `audio bench:` line):

| case | e60415c | review fixes |
|------|---------|--------------|
| stream ogg 32k | 0.73 / 0.14 / 0.00, never looped (600 frames) | 1.00 / 0.16 / 0.00, loop f643 (644 frames) |
| stream ogg 32k preloaded | 0.74 / 0.14 / 0.00, never looped | 0.72 / 0.17 / 0.00, loop f643 |
| stream wav 32k | 0.11 / 0.01 / 0.00 | 0.34 / 0.01 / 0.00, loop f360 |
| stream ogg 16k | 0.32 / 0.08 / 0.07 | 0.44 / 0.08 / 0.00, loop f359 |

  The PC numbers are scheduling noise at this size (all under 1 ms); what they show is that every Ogg case now
  reaches its loop and the seek scope is empty there (its decoding counts in `audio decode`). Mutation: 19 mutants on
  the new logic, 15 killed; the survivors are equivalent on the fixtures (the resync loop's own work check: stb_vorbis
  knows its position after the first packet that yields samples; following the work after the budget's first read in
  a frame; choosing an earlier page when a page's granule equals the target; the overshoot fallback, unreachable).

**Next (console, maintainer present):** `nnh run audio --script examples/audio/tests/bench.nnhs` on the Old 3DS XL
(Development). Expected: the WAV case's reads drop to one ~6–8 ms read every ~8 frames (a remaining spike over the
4 ms target unless step 6), the Ogg loop seeks to one window read, Ogg decode ~1.7 ms steady. If WAV or seek frames
still miss, step 6 (read-ahead thread) is the answer the data asks for.

#### Console run of c4a2b3c and what changed after it (2026-12-09)

The bench failed on the Old 3DS XL (Development; log `audio-20261209-151418`). `mix` and `memory` passed (0 frames
over 17.5 ms). The streamed cases "missed" 225/631 (Ogg 32 kHz), 220/639 (preloaded), 78/600 (WAV) and 164/600
(Ogg 16 kHz), but the preloaded and WAV cases averaged 16.71 ms, one display slot: most of those were jitter the
next frame made up, not lost slots. `audio music` worst 13.96 ms (Ogg 32 kHz, f222), 7.79 (preloaded, f599, 15
frames before the decoder's loop at f614), 11.67 (WAV, f328: one read), 10.69 (Ogg 16 kHz, f75); `audio read` worst
9.79 / 0 / 11.46 / 8.52 ms; `audio seek` 0.01 ms everywhere; every case looped (f630, f638, f358, f355).

- **Lost slots, the engine's way.** The bench judges spec 038's `profile::FrameMeter` (`slots_lost`, `stalls`) instead
  of frames over 17.5 ms; avg and worst stay as information. Targets unchanged: ≤ 1 slot lost per 600 frames streamed,
  0 in `mix` and `memory`.
- **Where a whole buffer could still come from.** `audio decode` includes `audio read` (the Ogg reader's 16 KB window
  refills happen inside a decode) and `audio seek`, so a frame's decode worst can be one window read (~8–10 ms on the
  console) plus a packet or two (~3.6 ms per 1024 frames at 32 kHz), with no whole-buffer decode at all; the preloaded
  case's 7.77 ms has no read and is the one the data can't explain yet. To settle it, the engine counts what its frame
  loop does (`music::stream_stats()`, experimental: whole-buffer fills of a low queue, the fewest frames queued at a
  top-up, the most frames decoded in a frame; tests `music_stream_stats_*`, 7 mutants killed) and the bench prints an
  `audio fills:` line per case with those, the first whole fill's frame and the worst frame of decode minus read and
  seek. In the simulator: 0 whole fills in every case, at least 6 849 frames queued (Ogg 32 kHz), at most 667 frames
  decoded in a frame (334 at 16 kHz).
- **The 3DS `stream_queued`** was checked against the fake's: it counts a buffer `NDSP_WBUF_QUEUED` whole and the
  `NDSP_WBUF_PLAYING` one minus `ndspChnGetSamplePos()` (the DSP's position in the buffer it plays; `voice_position()`
  relies on the same), and a `DONE` or `FREE` buffer not at all, as the fake does; `stream_buffer()` hands out the
  first buffer that is neither. Nothing on the host shows a difference; if the console's `queued min` falls under
  6 144 away from the loop while the simulator's doesn't, the platform's count (or a DSP that consumes faster than
  the frame) is the next suspect.

**Next console run** (`nnh run audio --script examples/audio/tests/bench.nnhs`): `mix`/`memory` lost 0; for each Ogg
case, `audio fills:` shows `whole 0` away from the loop (a whole fill only near the decoder's loop, ~23 frames before
the `loop f` frame) and `queued min` above 6 144 — then the decode worsts are reads (`decode-only` small, ~4 ms or
less) and step 6 (read-ahead) is the answer; if `whole` is above 0 with its first frame far from the loop, or
`decoded max` is about 4 096 outside it, the low rule fires mid-play on the console and `queued min` says by how much.

#### Console run of 0472c5d and the targets set from it (2026-12-09)

Old 3DS XL, Development. Lost slots by `FrameMeter`; times in ms:

| case | avg | lost | music worst (frame) | read worst | decode-only worst | whole fills | queued min | decoded max | seek worst |
|------|----:|-----:|---------------------|-----------:|------------------:|------------:|-----------:|------------:|-----------:|
| mix | 16.71 | 0/598 | 0.75 | 0 | 0.25 | 0 | — | 0 | 0 |
| stream ogg 32k | 16.90 | 7/631 | 15.44 (f293) | 10.41 | 7.83 | 0 | 6 911 | 667 | 0.01 |
| stream ogg 32k preloaded | 16.71 | 0/638 | 7.84 (f54) | 0 | 7.81 | 0 | 7 380 | 667 | 0.01 |
| stream wav 32k | 16.74 | 1/598 | 11.53 (f328) | 11.32 | 0.03 | 0 | — | 0 | 0.01 |
| stream ogg 16k | 16.77 | 2/598 | 11.27 (f76) | 9.27 | 2.70 | 0 | 8 636 | 334 | 0.01 |
| memory | 16.71 | 0/598 | 0.67 | 0 | 0.24 | 0 | — | 0 | 0 |

- **The decode budget holds on the console:** no whole fill, the queue never near the 6 144 mark, never more than the
  budget decoded in a frame. The 3DS `stream_queued` is not the problem.
- **Loop seeks are solved:** 0.01 ms at worst (65–75 ms before step 3).
- **What is left is reads:** a 16 KB window or a WAV buffer is one call of 9–11 ms; the cases that read while they play
  lose 1–7 slots per ~600 frames. Without reads (preloaded) the Ogg case loses none.
- **The Ogg decode worst is a packet or two:** 7.8 ms in the preloaded case with 667 frames decoded, so the plan's
  4 ms target does not hold for 32 kHz stereo decoding on the frame.

**Decided by the maintainer (2026-12-09):** merge with the measured targets (the reading cases' lost slots and music
worst reported only, pending step 6; the preloaded case at most 1 lost per 600 and music worst at most 8.5 ms; every
streamed case's seek worst at most 5 ms and a loop), and step 6 (read-ahead thread) on its own branch later.

### Step 6 (2026-12-09, branch `fix/music-readahead`; decision D75; console runs passed the same day)

- **Contract.** An explicit hint, `asset_read_ahead(stream, memory, bytes, ReadAheadPlan{next, end, restart})`, with
  `asset_read_ahead_bytes()` (3DS 64 KB, PC 0) and `asset_read_ahead_counts()`. It never changes what `asset_read_at()`
  returns; only music streaming asks, right after a streamed track opens (and after a hot-reload reopen), with memory of
  the `audio` tag freed after `asset_close()`, which stops the read-ahead first. The plan comes from the readers: a
  WAV's next offset, data end and loop point; an Ogg's file position, file end and loop page.
- **The ring** (`engine/platforms/shared/read_ahead_ring.*`, pure): chunks filled in file order and served as Hit, Wait
  or Miss; a miss re-aims it by a generation, a looping plan wraps the fills. 28 unit tests, a fuzz target
  (`fuzz_read_ahead`, mini-fuzz 2,000 runs: every read compared with the file) and 21 hand mutants: 19 killed; one
  removed as redundant code, one an early-out with the same result (a read longer than the ring).
- **The 3DS** (`read_ahead_3ds.cpp`): one thread, core 0, priority main − 1 (0x2F), 16 KB stack, created at the first
  hint, joined at `assets_unmount()` and shutdown; one `LightLock` + two `CondVar`s around the rings, a per-stream lock
  around each `FILE`, the file read outside the global lock; ≤ 4 streams; two 32 KB chunks each.
- **Core**: `StreamStats` gains `ahead_hits/waits/misses` and `slowest_miss_ns`; the fake platform reads ahead inline
  (`platform_fake::set_asset_read_ahead_bytes()`), and 11 music tests show the same WAV and Ogg samples with and without
  it, looping tracks with 0 misses, the memory back to idle after stop, crossfade and shutdown. Conformance
  `an_asset_stream_reads_the_same_bytes_with_read_ahead` runs on fake and PC.
- **Bench.** The reading cases are judged: ≤ 1 slot lost per 600 frames, music worst ≤ 8.5 ms (Ogg: its decoding) and
  ≤ 2 ms (WAV: a 16 KB copy), to be confirmed by the console run; an `audio ahead:` line per case. PC (pc-debug, not judged): every case 0 slots lost, worst frame
  17.3–17.7 ms, `audio ahead:` all 0 (the PC reads synchronously); `speech.nnhs` self-check `2611094F`.
- **Review fixes** (same branch): a byte check for the threaded path, which no host test runs
  (`music::set_read_ahead_check()`, Debug/Development: each hit read again from the file and compared; a switch,
  since it doubles the reads: off in the bench, on in the read-ahead page); the HOME/sleep page first verifies two
  streamed tracks (`verify.nnhs`, scripted), then after HOME and three lid closes requires read-ahead hits to grow,
  at most 1 miss and no wrong byte; reloaded streams unbuffered on the 3DS; misaligned memory and an already hinted
  stream declined with their own messages; a declined hint logged once; fake controls for declined hints and failed
  or wrong fills, with tests (declined, no memory, fill error, wrong bytes found, crossfade and a reload with other
  bytes giving the same samples, a fill that ends during a miss; fuzz ops for that and for close + attach).
- **Console results** (Old 3DS XL, 3ds-dev Development, commit `2ac6dd1f`):
  - `verify.nnhs` PASS, run twice: `bench/wav32k` 59 and 56 hits, 0 misses, every hit checked, 0 mismatches;
    `bench/ogg16k` 3 and 3 hits, 0 misses, 0 mismatches.
  - `bench.nnhs` PASS: every case 0 slots lost; the reading cases' reads all copies (0 misses, 0 waits).
  - `suspend.nnhs` with the maintainer: HOME once, the lid closed and opened three times, PASS on the screen.

| Case | Before D75 (`0472c5d`): lost / music worst | With D75 (`2ac6dd1f`): lost / music worst | Read-ahead (hits / misses) |
|------|--------------------------------------------|-------------------------------------------|----------------------------|
| stream ogg 32k | 7 / 631, 15.4 ms | 0 / 638, 7.81 ms (decode 7.78, read 0.46) | 10 / 0 |
| stream ogg 32k preloaded | 0 / 638, 7.8 ms | 0 / 637, 7.81 ms | — |
| stream wav 32k | 1 / 598, 11.5 ms | 0 / 598, 0.94 ms (read 0.39) | 79 / 0 |
| stream ogg 16k | 2 / 598, 11.3 ms | 0 / 598, 2.81 ms (decode 2.78, read 0.39) | 4 / 0 |
| mix, memory | 0 / 598 | 0 / 598 (mix 24.4 µs, memory 64.7 µs) | — |

**Conclusion:** the plan is done through step 6. No streamed case loses a display slot on an Old 3DS any more; a
read in the frame is a copy (≤ 0.46 ms), and what is left of a streamed Ogg case's worst frame is one or two packets
of decoding (≤ 7.8 ms at 32 kHz stereo, the same as preloaded), inside the 8.5 ms target. Step 7 (DSP-ADPCM music
or decoding on the system core) stays a later, separate spec, only if a game needs that CPU back.

## 3. Options and trade-offs (Old 3DS: one 268 MHz app core, syscore usable only by time slice)

Engine rules that constrain them: platform libraries never call core (`docs/architecture/platforms.md`); D21 puts
Ogg decoding and all music logic in core (`docs/architecture/decisions.md:29`); no exceptions/RTTI, no per-frame heap;
plan 008 already named "main-thread streaming" as a risk with "a later step moves feeding to a thread behind the same
contract" (`specs/008-audio/plan.md:211-213`). No decision covers audio threads yet. Music position is presentation only;
deterministic logic is not touched by any option below, but `MusicFinished` timing and `music::position()` depend on
`submitted`/`stream_queued` (`music.cpp:103-110`, `music_slots.cpp:221`) and must stay exact.

| Option | Fixes | Cost / risk |
|--------|-------|-------------|
| A. **Unbuffered stdio + larger reads** (platform: `setvbuf(_IONBF)` at open, skip `fseek` when already at the offset; core: WAV 16-bit LE read straight into the stream buffer, one 16 KB read per buffer) | (a) if H1 holds | Tiny, platform-local + one core reader. Also speeds every `assets::load`. Does nothing for decode bursts or for H2. |
| B. **libctru `FSFILE` directly** instead of stdio on romfs | (a) | romfs files have no public handle/offset; would mean parsing romfs metadata or a custom device. A gives the same IPC count with far less code. Not worth it. |
| C. **Per-frame decode budget** (core: keep one buffer in progress across frames, decode ~rate/60 × 1.25 frames each frame, catch up fully only when the queue is low) | (b): 13 ms bursts become ~1.7 ms steady | Core-only, unit-testable on the fake platform. Contract must allow a buffer to stay handed out across frames (3DS already does, `audio_3ds.cpp:31`, `:158`). `resume_reopened` math must count in-progress frames. Existing FR-3 tests that expect full top-up change. |
| D. **Platform read-ahead thread** (per stream a ring, e.g. 2 × 32 KB allocated at open; one thread fills it with large reads; `asset_read_at` serves from it, a miss reads synchronously and re-aims) | (a) fully, including H2 latency | On core 0 the thread costs almost no CPU (it sleeps in the FS IPC while the main thread runs); a priority above main gives low latency, below main it reads in the vsync wait. No core calls from the thread (rule kept). Needs an SPSC ring (atomics or `LightLock`/`LightEvent`), a contract note ("reads may be served from read-ahead") or a `asset_open` sequential hint, shutdown/HOME-suspend handling, a decision entry. Medium effort. |
| E. **Decode on syscore (core 1)** via `APT_SetAppCpuTimeLimit` + `threadCreate(..., core_id 1, ...)` (`libctru/include/3ds/thread.h:43-51`, `services/apt.h:515`) | (b) and frees ~10 % of core 0 | The decoder is core code: the platform would run a core-given function (a new contract for jobs; precedent: crash hooks). Syscore time is capped (typically 30 %) and jittery; all decoder state shared across threads; hardest to test. Only if C's steady 1.7 ms/frame is still too much. |
| F. **Memory-resident compressed music** (read the whole Ogg at `play`, decode from RAM; option or size threshold) | (a) for Ogg (100–200 KB per track) | Heap per playing track (×2 during a crossfade); one load-time read (fast after A). Not for WAV. Good fallback if H2. |
| G. **DSP-ADPCM music streams** (extend D61, `decisions.md:69`) | (b) entirely: the DSP decodes for free; 0.29× PCM bytes (~37 KB/s at 32 kHz stereo) | Needs D61's console spike first, per-buffer ADPCM context for streams, build conversion of music. Best long-term Old 3DS answer for CPU; larger files than Ogg. |
| `ndspSetCallback` (`ndsp/ndsp.h:174`) | wake-up signal only | Runs in ndsp's thread; fine to signal D's thread when a buffer finishes, never to decode or read in it. |

## 4. Recommended plan (verifiable steps)

Order: measure → cheap I/O fix → smooth decode → thread only if still needed. Each step is one small branch; PC checks
with `nnh run audio --pc --script examples/audio/tests/bench.nnhs` (pc-dev) and unit tests; console with
`nnh run audio --script examples/audio/tests/bench.nnhs` (Development).

1. **Split the cost (instrumentation only).** Profile scopes "audio read" (in `read_asset`, `music_slots.cpp:26`),
   "audio decode" (around `track.read` in `fill`), "audio seek" (loop seeks); bench lines gain `music worst`, `read`,
   `decode` per case, and a new line `audio bench: io 750 KB load X ms` (timed `assets::load("bench/wav32k.wav")`).
   *Done when* the lines print on PC and console. *Verifies* H1/H2 (io line), H3/H4 (worst frame = seek), decode per
   buffer.
2. **Unbuffered reads on the 3DS (option A, platform).** `setvbuf(_IONBF)` after `fopen` in `asset_open` and
   `asset_read`; remember the position to skip a redundant `fseek`. *Done when* console `io` line ≤ 300 ms (target set
   from step 1) and "stream wav 32k" music avg ≤ 2 ms; PC unchanged. If the io line does not move (H2), skip to step 6.
3. **Fewer, larger reads and cheap loops (core).** WAV: 16-bit LE PCM read straight into the stream buffer (one read
   per buffer); compute the loop page at open (load time) so the first loop does not scan; loop to frame 0 without
   re-opening stb_vorbis if the sample-exact loop tests still pass. *Done when* unit tests with a counting `ByteSource`
   assert ≤ 1 read per WAV buffer and no page scan after open, existing `test_music*`/`test_ogg_reader` loop tests green,
   fuzz `ogg`/`wav` 2 min on VM 120; console "audio seek" worst ≤ 5 ms.
4. **Decode budget per frame (option C, core).** At most one buffer in progress; per frame decode
   `ceil(rate/60 × 1.25)` frames, or a whole buffer when fewer than ~1.5 buffers are queued (no audible gap beats
   smoothness). Add bench case "stream ogg 32k preloaded" (option F as a bench aid, or a test-only memory source) to read
   decode cost without I/O. *Done when* fake-platform tests prove the per-frame decode bound, MusicFinished at the same
   frame as before, `position()` and hot-reload resume unchanged; console: every streamed case **missed ≤ 1/600**,
   music worst ≤ 4 ms (32 kHz stereo).
5. **Make streaming judged.** Bench: streamed cases judged like mix/memory (today measured only, `bench_scene.cpp:77`);
   targets from step 4. Docs: api/audio.md budget table, the plan-008 risk closed, a decision entry for the read/decode
   policy.
6. **Only if steps 2–4 leave read spikes > 2 ms (H2): read-ahead thread (option D)** in `assets_3ds.cpp`, core-0
   thread, ring allocated at open, contract comment updated, decision entry. *Done when* the console bench meets step 4's
   targets with the WAV case, a HOME/sleep cycle during streaming passes, and shutdown leaks nothing (`audio` tag).
7. **Later, separate spec:** DSP-ADPCM music (G) after D61's spike, or syscore decoding (E) if a game needs the ~10 %
   CPU back.
