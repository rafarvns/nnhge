# Plan 035: Audio for speech and mixing

Status: approved 2026-12-07 (written under the maintainer's delegation of specs 035–042; decisions D60, D61); **part A implemented; console: `speech.nnhs` passed on the Old 3DS XL (2026-12-09); the bench (`bench.nnhs`: AC-12's 60 Hz verdict, AC-13's streamed-music costs) pending**
Spec: [spec.md](spec.md) · Tasks: [tasks.md](tasks.md)

**Part A** (FR-1 to FR-12, FR-16) is the mixer at run time and is built now. **Part B** (FR-13 to FR-15) is the build
side (resampling, mix-down, the size report, compressed speech) and is designed here only as far as part A must
leave room for it; its tasks are listed at the end of [tasks.md](tasks.md) (spec Q2).

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | One API; every rule (ducks, fades, channels, rules, music from memory) is core logic (D21). The platforms gain one query, `voice_position()`. Part B's compressed format is a platform matter the game never sees |
| II 3DS constraint | ✅ | Fixed state of about 1 KB in total; no new linear memory; music from memory copies PCM into the existing stream buffers (no decode); the per-frame step is a loop over ≤ 22 voices, 4 groups and 4 rules, target < 0.05 ms on the Old 3DS (AC-12, console pending) |
| III Build speed | ✅ | `<nnh/audio.hpp>` adds only `<cstddef>`; new code is a few small `.cpp` files in the core library |
| IV Event-driven | ✅ | No new event: `SoundFinished` and `MusicFinished` keep their meaning; ducks and fades are state the engine advances, read by queries |
| V No hidden costs | ✅ | No allocation after `init()` (AC-8 counts it); no `virtual`; the rule check is O(voices × rules) per frame |
| VI Spec + test first | ✅ | Every rule is unit-tested on the fake platform first (AC-1 to AC-8); output by the example and the console |
| VII Small files | ✅ | `music.cpp` (337 lines) is split before it grows; each new concept gets its own file (ramp, duck, channel, facts) |
| VIII Documented API | ✅ | Header comments, `docs/api/audio.md` (new sections, the limit in bytes, a "Costs" section), the example's speech page |
| IX Clean and legal | ✅ | Part A adds no third-party code. Part B's DSP-ADPCM encoder is written for the engine from the format's public description |
| X Safe by default | ✅ | The facts reader is bounded (a fixed scratch, a fixed number of chunks, pages checked by CRC) and gets a fuzz target; clamps, asserts on bad times |
| XI Opt-in, never in the way | ✅ | A game that calls none of it behaves as today (spec 008's tests unchanged); music from memory links nothing new into a game without music |
| XII Keep the promise | ✅ | Additive only: new functions, one enumerator appended, a constant's value (`kAudioGroupCount` 3 → 4), new types. The additions are born experimental; `<nnh/audio.hpp>` becomes "stable with experimental parts". Part A adds no keyword, script command or `nnh` option |

## Design

### Decisions

- **D60 (new):** the run-time mixer of spec 035: duck envelopes per group and per rule, voice fades, the one-at-a-time
  channel and music from memory are core logic stepped once per `nnh::frame()` in whole frames, from times given in
  seconds; music from memory goes through the existing stream path as a third track source. See
  [decisions.md](../../docs/architecture/decisions.md).
- **D61 (new, part B, proposed):** the build converts audio per folder and can keep speech as DSP-ADPCM mono; every
  platform decodes it to 16-bit at load until the console spike lets the 3DS play it natively.
- D21 holds: the platform plays voices and streams, core owns the rules. D52 holds: under spec 030's pause the audio
  holds; the held ticks never run the audio's frame step, so ducks and fades hold too (Q11).

### The answers in short

Q1 one new group `Interface` (value 3; `kAudioGroupCount` 4). Q2 one spec, parts A and B. Q3 FR-2's manual duck and
FR-3's rules, at most 4, named by their pair of groups. Q4 DSP-ADPCM mono, safe path first (part B). Q5 FR-9 in two
forms (by path, and a pure one over bytes). Q6 the streaming fix is separate. Q7 seconds, turned into whole 60 Hz
frames at the call. Q8 overloads taking a `Sound`. Q9 lands when built. Q10 a reloaded `Sound` playing as music goes
on at the same sample. Q11 ducks and fades hold under the debug pause. Q12 new build keywords are stable from their
first release.

### Public API

All in `<nnh/audio.hpp>`; everything below that is new is experimental (`docs/api/stability.md` gains the list).

```cpp
#include <cstddef>
#include <cstdint>
#include "nnh/result.hpp"

namespace nnh {

enum class AudioGroup : std::uint8_t { Effects, Music, Dialogue, Interface }; // Interface: new (Q1)
inline constexpr int kAudioGroupCount = 4;                                    // was 3

/// The largest sound load_sound() decodes, in bytes of 16-bit samples (FR-10): 4 MiB, which is about 65 s mono
/// or 32 s stereo at 32 kHz. Longer audio is music (streamed).
inline constexpr std::size_t kMaxSoundBytes = 4u * 1024 * 1024;

/// What a sound file holds, read without decoding it (FR-9).
struct SoundInfo {
    std::uint32_t frames = 0;  ///< sample frames (samples per channel)
    std::uint32_t rate = 0;    ///< Hz
    int channels = 0;          ///< channel count: 1 or 2
    std::size_t bytes = 0;     ///< the memory load_sound() takes for it (16-bit: frames × channels × 2)
    float seconds = 0.0f;      ///< frames / rate
    bool fits() const { return bytes > 0 && bytes <= kMaxSoundBytes; }
};

/// How a group ducks (FR-2, FR-3). Times in seconds, turned into whole 60 Hz frames when the call is made.
struct Duck {
    float level = 0.3f;    ///< 0..1: the factor the group moves to
    float attack = 0.15f;  ///< seconds to reach `level`
    float hold = 0.5f;     ///< seconds it stays down after a release is asked
    float release = 0.5f;  ///< seconds back to 1 after the hold
};
inline constexpr int kMaxDuckRules = 4;

namespace audio {

// Fades (FR-4): the voice's own volume moves to `volume` in whole frames, from the next nnh::frame(); also during a
// scene transition; waits while the voice or its group is paused, and under the debug pause. A later set_volume()
// or fade() on the voice replaces it. fade_out() moves to 0 and then stops the voice (no SoundFinished).
void fade(Voice voice, float volume, float seconds);
void fade_out(Voice voice, float seconds);
/// Seconds of the clip a voice has played (looping voices wrap); 0 for a stale handle. Follows the audio output:
/// for presentation, not part of the "same bits everywhere" promise (FR-7).
float position(Voice voice);

// Ducking (FR-1 to FR-3). The duck multiplies a group: voice × group × duck × master. set_volume(group) and
// volume(group) never see it.
void duck(AudioGroup group, const Duck& duck);  ///< down to duck.level over duck.attack, until release_duck()
void release_duck(AudioGroup group);            ///< after the hold, back to 1 over the release
float duck_level(AudioGroup group);             ///< the group's current factor (the lowest of its ducks), 0..1
/// While any voice of `sounding` plays (paused voices don't count), duck `target`. A rule for the same pair is
/// replaced. Errors: LimitReached (kMaxDuckRules rules), InvalidArgument (sounding == target), Unsupported before
/// init().
Result<void> duck_while(AudioGroup sounding, AudioGroup target, const Duck& duck);
void stop_ducking(AudioGroup sounding, AudioGroup target); ///< removes the rule; its duck releases as asked

// A sound's facts without loading it (FR-9, FR-16). By asset path ("speech/line1" → .wav, else .ogg): needs the
// assets, not audio output or a sound slot. Over a file's bytes: a pure function, also before nnh::init() (a
// game's host tests). Errors: NotFound, InvalidArgument, Unsupported (format), Corrupted (never a guess).
Result<SoundInfo> sound_info(const char* path);
Result<SoundInfo> sound_info(const void* bytes, std::size_t size);

} // namespace audio

/// Plays at most one voice (FR-6): play() on a sounding channel replaces its voice. A value the game owns;
/// destroying it does not stop its voice. ("Channel" is never a file's channel count.)
class SoundChannel {
public:
    struct Options {
        AudioGroup group = AudioGroup::Dialogue;
        std::uint8_t priority = 192;
        float cut_fade = 0.0f; ///< seconds a replaced voice fades out over before it stops (0: cut at once)
    };
    SoundChannel() = default;
    explicit SoundChannel(const Options& options);

    /// Plays `sound` with `options` (its group and priority are the channel's), replacing the voice it plays
    /// (no SoundFinished for that one). On a paused channel the new voice starts paused.
    Voice play(const Sound& sound, PlayOptions options = {});
    void stop();
    void set_paused(bool paused);
    bool paused() const;
    bool playing() const;     ///< its voice is live (a paused voice is playing)
    Voice voice() const;      ///< {} when nothing plays
    float position() const;   ///< audio::position(voice())

private:
    Options options_{};
    Voice voice_{};
    bool paused_ = false;
};

namespace music {
// Music from memory (FR-8): a Sound the game holds, with every option and query of a streamed track (loop points;
// loop_start 0 = the LOOPSTART tag its Ogg file had). The game keeps the Sound alive; destroying it stops the music
// (no MusicFinished). Errors: InvalidArgument (an invalid Sound, a loop point past the end), Unsupported before init().
Result<void> play(const Sound& sound, const Options& options = {});
Result<void> crossfade(const Sound& sound, float seconds, const Options& options = {});
} // namespace music
} // namespace nnh
```

Naming: `fade`, `duck`, `duck_level` sit beside `set_volume`/`volume`; `release_duck` avoids a bare `release()` in a
namespace where `stop` and `set_paused` act on voices. `SoundChannel` (not `Channel`, not `VoiceChannel`) keeps
"channel count" and `Voice` apart (spec FR-6). `Duck` is a plain struct with designated initialisers, like
`PlayOptions`.

### Behaviour, frame by frame

`nnh::frame()` calls `detail::audio_frame()` once (after input, before the events are dispatched: today's place).
It now does, in this order:

1. **Voices that ended** (unchanged): the platform's `voice_playing()` (or the clock without output) ends them; each
   publishes `SoundFinished`, except a voice marked *quiet* (one a channel replaced with a cut fade).
2. **Voice fades** step once: a voice whose fade is running and that is not paused (its own pause or its group's)
   moves one frame; a `fade_out` that reached 0 stops the voice without an event.
3. **Rules** look at the voices: a rule's source is *sounding* when any live voice of its group is unpaused. A rule
   that starts sounding starts its attack from its current value; one that stops sounding starts its hold.
4. **Duck envelopes** step once (the manual one of each group and each rule); a group's factor is the lowest of the
   envelopes that target it, written into the mixer.
5. **Re-send** what changed: `voice_update()` for each voice whose fade moved or whose group's factor changed;
   music's `mix_changed()` when the Music factor changed (a streamed track or one from memory).
6. **Music** (unchanged): fills the streams and ends tracks (`MusicFinished`).

A call made by the game during frame N (a `duck`, a `fade`, a `play`) is seen by the step of frame N + 1, so "after
k frames" means k calls of `nnh::frame()` after the call. During a scene transition `nnh::frame()` still runs, so
fades and ducks go on (FR-4). Under spec 030's pause the held ticks return before step 1, so everything holds and
goes on from the same value after the resume (Q11); `audio_hold()` already holds the platform's voices.

**Ramps.** A ramp holds `from`, `to`, `total` and `done` frames; its value is `to` when `done ≥ total`, else
`from + (to − from) × done / total` in `float`. It lands exactly on `to` on its last frame and never overshoots
(AC-1). Seconds become frames by `round(seconds × 60)`; a negative or non-finite time asserts in Debug and
Development and counts as 0 in Release; times above one hour are clamped to one hour (FR-11). Volumes and levels are
clamped to 0..1 (`clamp_volume`, which already maps NaN to 0).

**A duck envelope** has a phase: *idle* (value 1), *down* (ramp to the level), *holding* (the ramp goes on; a
counter of hold frames runs), *up* (ramp to 1, then idle). `duck()` or a rule that starts sounding → *down* from
the current value. `release_duck()` or a rule that stops sounding → *holding*; when the counter ends → *up* from the
current value. A new *down* during *holding* or *up* starts from the current value, so two lines of speech within
the hold never let the music rise (AC-2), and no request ever jumps.

**Channels.** `play()` stops the current voice (or, with `cut_fade > 0`, gives it a `fade_out` and marks it quiet,
so it ends without an event even if it reaches its end during the fade), then plays the new sound with the
channel's group and priority, paused if the channel is paused. The handle of a voice replaced with a cut fade stays
live until its fade ends (documented). If every voice is busy with higher priorities the new sound is dropped as
`audio::play` drops it and `voice()` is `{}`.

**Position.** With audio output, `platform::voice_position(index)` gives the frame the hardware is at (3DS
`ndspChnGetSamplePos`, the PC mixer's cursor, the fake's value); without output, a per-voice counter
`silent_frames` advanced by `seconds × rate × pitch` per frame while unpaused, wrapped for a loop. Divided by the
sound's rate.

**Music from memory.** `MusicTrack` gains a third source kind beside WAV and Ogg: memory, which copies frames from
the `Sound`'s 16-bit samples into the stream buffers. The loop point, crossfade, fades, pause, `position()` and
`MusicFinished` are the existing music code, unchanged, so AC-6's bodies run for both sources. Core keeps a
read-only pointer to each sound's samples (`SoundSlot::pcm`, from `platform::SampleInfo::frames`, documented as
valid until `sample_destroy()`), and the Ogg decoder's `LOOPSTART` tag in `SoundSlot::loop_start`. Without audio
output there are no samples: the track keeps time by the clock, as streamed music does today. `Sound::reset()` and
a hot reload reach music through two new `MusicHooks` entries (`sound_gone`, `sound_reloaded`), set only once a game
used music, so a game without music links none of it. A reloaded `Sound` playing as music rebinds to the new
samples at the same position, clamped as `music_reload_reopen` does for files (Q10).

**Facts.** `detail::read_sound_facts(const ByteSource&)` reads a bounded part of a file through offset reads: a WAV
file's RIFF header and its chunk headers (at most 64 chunks walked, `fmt ` checked as `parse_wav` checks it, the
`data` size inside the file), or an Ogg file's first page (CRC checked; the Vorbis identification header: channels,
rate) and its last page (searched backwards from the end within 65,307 bytes, the largest Ogg page; CRC checked,
same serial; its granule position is the length). It uses a 4 KiB static scratch, no heap, and never decodes audio
(no stb_vorbis). The path form opens the asset with `platform::asset_open`/`asset_read_at`; the bytes form reads
from memory. AC-7 compares it with `load_sound` for every fixture.

### Events introduced

None (constraint IV). `SoundFinished` and `MusicFinished` keep their meaning; the only new rule is that a voice
replaced by a channel or stopped by `fade_out` publishes nothing, like `stop()`.

### Files

Every path below `engine/core/` unless it says otherwise. Sizes are aims.

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `include/nnh/audio.hpp` | changed | The API above (about +100 lines) |
| `src/audio/ramp.hpp` | new | `Ramp` (frames) and `frames_from_seconds()`; pure, header only |
| `src/audio/duck.hpp`, `duck.cpp` | new | `DuckEnvelope` and `Ducker` (the manual envelope per group, the rule table, the factor per group); pure |
| `src/audio/mix.hpp`, `mix.cpp` | changed | Four groups; the duck factor in `params()` |
| `src/audio/voice_table.hpp` | changed | `VoiceState` gains `fade` (`Ramp`), `fade_stops`, `quiet`, `silent_frames` |
| `src/audio/mix_frame.cpp` | new | Steps 2 to 5 of the frame (fades, rules, envelopes, re-send), with the `"audio mix"` profile scope |
| `src/audio/voice_fade.cpp` | new | `audio::fade`, `fade_out`, `position` |
| `src/audio/duck_api.cpp` | new | `audio::duck`, `release_duck`, `duck_level`, `duck_while`, `stop_ducking` |
| `src/audio/channel.cpp` | new | `SoundChannel` |
| `src/audio/sound_facts.hpp`, `sound_facts.cpp` | new | The bounded facts reader (pure) |
| `src/audio/sound_info.cpp` | new | `audio::sound_info` by path and by bytes |
| `src/audio/audio.cpp`, `audio_internal.hpp` | changed | The frame order; `SoundSlot::pcm`, `loop_start`; `kMaxSoundBytes` now the public one; two `MusicHooks` |
| `src/audio/sounds.cpp` | changed | Keeps `pcm` and `loop_start`; `LimitReached` names the size and the limit (FR-10); `reset()` tells music |
| `src/audio/sound_reload.cpp` | changed | Tells music when a slot it plays is reloaded |
| `src/audio/music_slots.hpp`, `music_slots.cpp` | new | The slot table, open, close and fill, moved out of `music.cpp` unchanged (VII) |
| `src/audio/music.cpp` | changed | The public `music::` calls, plus the `Sound` overloads |
| `src/audio/music_track.hpp`, `music_track.cpp` | changed | The memory source |
| `contract/nnh/platform/audio.hpp` | changed | `voice_position()`; `SampleInfo::frames` stays valid until `sample_destroy()` |
| `engine/platforms/pc/src/audio_pc.cpp`, `audio_mixer_pc.*` | changed | `voice_position()` from the mixer's cursor |
| `engine/platforms/3ds/src/audio_3ds.cpp` | changed | `voice_position()` = `ndspChnGetSamplePos` |
| `engine/platforms/fake/src/audio_fake.cpp`, `include/nnh/platform_fake.hpp` | changed | `voice_position()` and `fake::set_voice_position()` |
| `CMakeLists.txt` of core | changed | The new sources |
| `tests/audio/test_ramp.cpp`, `test_duck.cpp`, `test_duck_rules.cpp`, `test_voice_fade.cpp`, `test_groups.cpp`, `test_channel.cpp`, `test_voice_position.cpp`, `test_music_memory.cpp`, `test_sound_facts.cpp`, `test_audio_misuse.cpp`, `test_mixer_alloc.cpp` | new | AC-1 to AC-8 |
| `tests/audio/test_music.cpp` | changed | Its bodies take a source (a path or a `Sound`) and run for both (AC-6) |
| `tests/data/audio/` | new | Facts fixtures: truncated and corrupted WAV and Ogg, a WAV with a large `LIST` chunk, an Ogg with a `LOOPSTART` tag |
| `tests/fuzz/fuzz_targets.cpp`, `tests/fuzz/libfuzzer_sound_facts.cpp`, `tests/CMakeLists.txt` | new/changed | The `sound_facts` fuzz target (mini-fuzz and libFuzzer) |
| `examples/audio/` | changed | Two scenes: the mixer page (today's, unchanged) and a speech page; `make_sounds.py` makes the speech lines, a loop and the bench tracks; `tests/speech.nnhs`, `tests/bench.nnhs` |
| `docs/api/audio.md`, `docs/api/stability.md`, `docs/architecture/decisions.md`, `docs/ROADMAP.md`, `CHANGELOG.md`, `specs/README.md`, `CLAUDE.md` | changed | Docs |

The `music.cpp` split comes first and changes no behaviour (spec 008's and 031's music tests stay green), so the
memory source lands in files under the size rule.

### Data and memory

| What | Size (3DS) | Where |
|------|-----------|-------|
| `Mixer`: 4 group volumes, pauses, duck factors | ~40 B | static (`AudioState`) |
| `Ducker`: 4 manual envelopes + 4 rules (pair, `Duck` in frames, envelope) | ~200 B | static |
| `VoiceState` growth: a `Ramp` (16 B), two flags, `silent_frames` (8 B) | ~28 B × voices (≤ 22: ≤ 616 B) | the existing voice table (heap at `init()`, tag `audio`) |
| `SoundSlot` growth: `pcm` pointer, `loop_start` | 12 B × `max_sounds` | the existing sound table |
| `SoundChannel` | 8 B | the game's |
| Facts scratch | 4 KiB | static (BSS) in `sound_facts.cpp`, linked only if `sound_info` is called |
| Music from memory | 0 new: the existing stream buffers; the `Sound` is the game's | — |

No allocation after `nnh::init()` (FR-12): test `mixer_makes_no_allocation` runs 600 frames of ducks, fades, rule
changes and channel plays under the test framework's `operator new` counter and `nnh::mem` stats (AC-8).

Time: the frame step is O(voices × rules + voices); on the Old 3DS a target of < 0.05 ms (AC-12), read from the
`"audio mix"` profile scope by the example's bench. Copying a memory track costs one `memcpy` of a stream buffer
(16 KiB stereo) every ~0.13 s at 32 kHz.

### Platform work

- **pc:** `voice_position()` reads the software mixer's per-voice cursor (in sample frames, wrapped for loops) under
  the mixer's lock.
- **3ds:** `voice_position()` returns `ndspChnGetSamplePos(voice)`; nothing else changes in part A. The bench case
  measures the streamed music's cost per format (AC-13) and the mixer step (AC-12).
- **fake:** `voice_position()` returns a value the test sets with `fake::set_voice_position(voice, frames)` (0 at
  `voice_start()`); the existing `sample_frames()` lets the memory-source tests compare the stream log with the
  sound's samples.

### Part B, as far as part A leaves room for it

Keywords on `nnh_add_game()` (named for review in part B's plan, stable from their first release, Q12): per folder,
a target rate, mono mix-down, a maximum rate to report, and "compressed". `nnh-assetc audio` converts with the WAV
and Ogg readers the fuzz targets cover, prints one line per sound (rate, channel count, length, bytes) and fails
for a file over `kMaxSoundBytes`. Compressed clips are a new container (`.nnhadpcm`: the DSP-ADPCM coefficients,
frames, loop point) that `load_sound` finds after `.wav` and `.ogg`; `sound_info` reads its header; core's decoder
(pure, fuzzed) turns it into 16-bit on every platform at first (the safe path, Q4); the contract later gains
`sample_create_adpcm()` for the 3DS's native playback, used once `examples/audio/tests/adpcm.nnhs` passes on the
console. Nothing in part A's API changes for it: `SoundInfo::bytes` then reports the compressed size.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1, FR-2 | `test_ramp.cpp` (lands exactly, never overshoots, rounding of seconds); `test_duck.cpp`: AC-1 (0.3 on frame 12, `volume(group)` unchanged, the fake's gain = voice × group × duck × master every frame, hold 50 + release 40 reaches 1 on frame 90), a new request starts from the current value |
| FR-3 | `test_duck_rules.cpp`: AC-2 (two speech voices 30 frames apart, hold 50: the music never rises; back to 1 exactly hold + release frames after the second ends), the lowest level wins, a paused voice releases, a fifth rule is `LimitReached`, a rule for the same pair replaces, `stop_ducking` releases |
| FR-4 | `test_voice_fade.cpp`: AC-3 (a 16-frame `fade_out` during a 20-frame transition *out* with no scene update: volume 0 and stopped before the covered frame; under spec 030's pause for 100 frames the fade and a duck read the same value and end as many frames after the resume; a paused voice's fade waits; `fade_out` publishes nothing; a stale handle does nothing; `set_volume` replaces a fade) |
| FR-5 | `test_groups.cpp`: AC-4 (effects paused, an Interface and a Dialogue voice keep playing, each with its own volume); the three old groups keep their values |
| FR-6, FR-7 | `test_channel.cpp`: AC-5 (three plays in three frames: one live voice, two stale handles, one `SoundFinished`; position grows and stands still while paused; with `cut_fade`, the replaced voice reaches 0 and publishes nothing even if it ends during the fade; a paused channel starts its next voice paused); `test_voice_position.cpp` (fake position, wrap for loops, the silent clock, pitch) |
| FR-8 | `test_music_memory.cpp` + `test_music.cpp`'s bodies run for both sources: AC-6 (loop point, crossfade both ways, `position()`, `MusicFinished`, `stop(fade)`, pause, the Music duck); destroying the `Sound` stops the music without an event; a reloaded `Sound` goes on at the same sample (Q10) |
| FR-9, FR-10 | `test_sound_facts.cpp`: AC-7 (every WAV and Ogg fixture's facts equal `load_sound`'s; truncated and corrupted fixtures answer `Corrupted`; the path and the bytes forms agree; `fits()`); the `LimitReached` message names both sizes; the fuzz target `sound_facts` (mini-fuzz in `nnh_tests`, libFuzzer on the Linux VM) |
| FR-11 | `test_audio_misuse.cpp`: AC-8 (AC-1 to AC-5's bodies with the fake's audio output off; level 1.5 → 1, target −1 → 0; a negative and a NaN time assert in Debug/Development and act as 0 in Release, through the `asserts_or_is_ignored` helper the other modules use) |
| FR-12 | `test_mixer_alloc.cpp`: 600 frames, 0 `operator new` calls, no `nnh::mem` growth; spec 008's tests unchanged; the `pc-release` `hello` symbol list has no new audio symbol (a game without audio) |
| FR-16 | `test_sound_facts.cpp`: the bytes form without `nnh::init()`; part B adds the comparison with the build's printed lines (AC-8's last sentence, AC-9) |
| AC-11 | `examples/audio/tests/speech.nnhs` in the simulator and on the Old 3DS XL (`nnh: PASS`, 2026-12-09) |
| AC-12, AC-13 | `examples/audio/tests/bench.nnhs` on the Old 3DS XL: still failing (2026-12-09: `mix` and `memory` miss 1 frame of 600; streamed music being fixed); the numbers go into `docs/api/audio.md`'s "Costs" with the case and the date |

Goldens: no example golden changes. The mixer page of `examples/audio` keeps its behaviour (AC-8): the default
`AUDIO_DEMO` is that page, its screenshot is compared before and after.

## Risks and alternatives

- **The rule's view of "sounding" is one frame late.** A voice started in frame N is seen by the step of N + 1, so
  the duck starts one frame after the line. Accepted: one frame is 17 ms and the attack is longer; documented.
- **The 3DS's sample position near a loop or after a pause** may not be exact; FR-7 already keeps position out of
  the determinism promise, and the console run looks at the subtitle-style readout of the speech page.
- **Music from memory copies instead of playing the sample on a voice.** A voice would cost no copy, but `ndsp`
  cannot loop to a loop point inside one wave buffer without extra buffers, and two code paths would make crossfades
  and `position()` differ between sources. The copy is a few µs per buffer and keeps one behaviour (AC-6).
- **The 4 MB limit** makes long tracks from memory impossible as `Sound`s (a stereo 32 kHz track over ~32 s).
  Alternative considered: a larger limit for music from memory. Not taken: the constant stays one number (FR-10); it
  is for the maintainer to raise.
- **Ducks re-send voice parameters every frame they move**: up to 22 `voice_update` calls per frame during an
  attack. On the 3DS that is a mix-array write per channel; measured by AC-12.
- **Splitting `music.cpp`** could disturb the reload code; mitigated by moving code unchanged in its own task with
  spec 008 and 031's tests green before and after.

## Part A: implementation notes (2026-12-07)

**Stage 0 results.** `ctest` pc-debug green before any change (114 audio tests). The mixer page's screenshot
(`NNH_EXIT_AFTER_FRAMES=60`, `build/logs/035-audio-before.png`) is **byte-identical** after the page became a scene.
`nm -C` of `pc-release` `hello`: no core symbol of the spec (ducks, fades, rules, channel, facts, music from memory);
the only new symbols are the platform's `voice_position()` and the PC mixer's, which live in the platform's audio file
(linked with any audio). `music.cpp` was split first with every music test green before and after.

**Refinements found while building:**

- *Removed rules* (`stop_ducking`): the rule's envelope releases into one "removed" envelope per target group; when two
  removed rules overlap, the group keeps the lower one (the higher is hidden by the minimum anyway). Bounded: 4 manual,
  4 rule and 4 removed envelopes.
- *The frame a rule sees.* A rule's source that stops sounding releases in the step of the frame its last voice ended
  (that frame counts as the first of the hold), so the duck is back to 1 on the (hold + release)-th frame counted from
  it, exactly as a `release_duck()` made before that frame. The speech page logs it: "60 frames after the last line".
- *The mixer step registers on first use* (`MixHooks`, like music's hooks), so a game that never ducks, fades or uses a
  channel runs no step and links none of it (FR-12). Voice clocks without output gained `silent_frames` (position).
- *Music from memory* lives in `music_memory.cpp`; `music.cpp` and it share `slot_for_new`/`take_over`, and the reload
  path of spec 031 became `resume_reopened(slot, reopen)` for a file or a Sound's samples. A memory slot is never
  reopened as a file by music's reload kind (`music_reload_active` excludes it). New profile scope `"audio music"`.
- *Sound facts*: an Ogg file's last page must carry the end-of-stream flag and the first page's serial, so a cut-off
  file is `Corrupted` (load_sound would still play the part it has); a format load_sound refuses is `Unsupported`.
  `read_wav_fmt` is shared with `parse_wav`.
- *`LimitReached`'s message*: `nnh::Error` keeps 64 characters, so the numbers come first (`4194308 B > limit 4194304 B:
  "path"`); the log line has the full sentence.
- *AC-3's debug pause*: the fake platform queues at most 64 requests, so the test holds two pauses of 60 ticks (120
  held ticks) inside the fade and the duck instead of one of 100.
- *The example's self-check* reads the Interface and Dialogue ducks only (no rule targets them, so the sum doesn't
  depend on when the hardware ends a voice): golden `2611094F` (pc-debug, 2026-12-07).
- *The spec's tests* are listed in `tests/audio_mixer.cmake`.
- TDD note: the duck rules (T2.1) and the facts reader (T6.1) were written in the same sitting as their tests; their
  red was the build failing on the missing code, not a failing assertion.

**A spec 008 bug found on the way.** The Linux ASan pass caught `decode_sound` reading an Ogg file through a byte
source declared inside the Ogg branch after that block ended (only for files over the decoder's 16 KB input buffer;
the new facts test loads a 21 KB one). Fixed (the source lives for the whole function), regression test
`an_ogg_larger_than_the_decoders_input_loads_whole`. **Checks:** `ctest` pc-debug and pc-release green (412 and 364),
`3ds-release` and `3ds-dev` without a warning, Release strings clean (`audio`/`hello` `.3dsx` and `.exe`), Linux `fast`
(GCC 13, ASan/UBSan: 4298 tests, 0 failures; `fuzz_sound_facts` 2 min, 4.8 M runs). The independent review and the
`final` Linux pass (T8.2) followed: see "Part A results" below.

**Part A results (T8.2, 2026-12-07).** The independent [review](../../docs/reviews/2026-12-07-spec-035.md) found no
blocker; two important findings (a paused channel with a cut fade leaked the replaced voice; a hot reload announced a
replaced channel voice with `SoundFinished`) and two smaller ones (`cut_fade` escaped FR-11's time rule; a facts test
crashed the run instead of failing a check) were fixed test-first; four nits are left for the maintainer, among them
the removed-rule envelope above. Seven key lines mutated by hand were each caught. `ctest` pc-debug 412/412 and
pc-release 364/364, `3ds-release` and `3ds-dev` without a warning; Linux `final`: GCC 13 full ctest (one run of spec
028's `ui_check_script_pc` raced its first line, 5 reruns passed), GCC 14 and 32-bit 4301 tests, ASan/UBSan clean,
`fuzz_sound_facts` 10 min (26.2 M runs) clean. Stage 9 (the console) is next.

**Numbers (PC simulator, Debug, 2026-12-07; `bench.nnhs`, not judged in Debug):** `mix` scope 3.2 µs per frame (ducks
moving, three voices); `"audio music"` per frame: streamed Ogg 32 kHz 120 µs, WAV 32 kHz 22 µs, Ogg 16 kHz 58 µs, the
track from memory 2–3 µs. The console numbers: `speech.nnhs` passed; the bench is pending (stage 9, T9.2).

## Constitution Check (after design)

No change from the check before design. Two points were looked at again: the contract gains one function
(`voice_position()`), which every platform implements (I, D21 unchanged); and the header's growth stays light (III:
only `<cstddef>`, no new include in the stable part). The new public surface is all experimental (XII), and the
stability page lists it.
