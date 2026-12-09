# audio — sound effects, music and the mixer

Header: `<nnh/audio.hpp>` · Specs: [008](../../specs/008-audio/spec.md), [035](../../specs/035-audio-speech-and-mixing/spec.md)
· Files: [assets.md](assets.md)

> Status: **implemented** (spec 008): PC simulator (SDL 3) and 3DS (DSP), verified on an Old 3DS XL
> (2026-11-18). Spec 035 part A (the `Interface` group, [ducking](#ducking), [fades and position](#fades-and-position),
> the [SoundChannel](#one-voice-at-a-time-soundchannel), [music from memory](#music-from-memory),
> [sound facts](#a-sounds-facts-without-loading-it)): **implemented**; on the Old 3DS XL `speech.nnhs` passed
> (2026-12-09), and so did the bench (`bench.nnhs`, every case 0 slots lost) and the read-ahead checks (`verify.nnhs`,
> `suspend.nnhs`) with D75's read-ahead the same day ([Costs](#costs)).
> Experimental in 1.x: spec 035's additions (each section says so) may change in a minor release; every change is
> listed in the [changelog](../../CHANGELOG.md) ([stability.md](stability.md#experimental-in-1x)). Example: [`examples/audio`](../../examples/audio/main.cpp) (the mixer
> page and the speech page).

Put WAV or Ogg Vorbis files in the game's [assets](assets.md) folder. Load each one once, then play it as
many times as you like. Every play is a **voice** with its own volume, pan and pitch.

```cpp
auto loaded = nnh::load_sound("sfx/jump");         // assets/sfx/jump.wav (or .ogg)
if (!loaded) {
    NNH_LOG_ERROR(game, "%s", loaded.error().message);
    return;
}
nnh::Sound jump = std::move(loaded.value());
nnh::audio::play(jump);                                                     // fire and forget
nnh::Voice engine = nnh::audio::play(motor, {.volume = 0.6f, .loop = true}); // keep the handle to change it
nnh::audio::set_pitch(engine, 1.0f + speed / 200.0f);
```

## Sounds

| API | |
|-----|-|
| `Result<Sound> load_sound(path)` | `path` without extension: `"sfx/jump"` → `sfx/jump.wav`, else `sfx/jump.ogg`. Decodes the whole file into memory; load time only |
| `Sound::valid()`, `duration()`, `reset()` | loaded; length in seconds; free it now (its voices stop first). Move-only, like `Texture` |

- Formats: WAV (PCM 8 or 16-bit) and Ogg Vorbis, mono or stereo, 8000–48000 Hz. The **build** checks
  every `.wav`/`.ogg` in the assets folder and fails, naming the file, for anything else (24-bit,
  3 channels, 96 kHz, Opus…; [cmake.md](../tech/cmake.md#common-changes)).
- A decoded sound is 16-bit and at most **`kMaxSoundBytes` = 4,194,304 bytes** (4 MiB). Longer audio is music
  (streamed, see [Music](#music)). On the 3DS, 32 kHz or less saves memory; the hardware plays any rate. In seconds:

  | Rate | Mono | Stereo |
  |------|------|--------|
  | 16 kHz | 131 s | 65 s |
  | 22.05 kHz | 95 s | 47 s |
  | 32 kHz | 65 s | 32 s |
  | 44.1 kHz | 47 s | 23 s |
  | 48 kHz | 43 s | 21 s |

  `audio::sound_info()` tells a file's decoded size before loading it ([below](#a-sounds-facts-without-loading-it)).
- Memory: decoded samples live in `Linear` memory (the 3DS DSP reads them), counted under the tag `audio`
  ([memory.md](memory.md)).

## Voices

| API | |
|-----|-|
| `Voice audio::play(sound, options = {})` | starts a voice. `PlayOptions`: `volume` 0..1, `pan` -1..1, `pitch` 0.25..4, `loop`, `group`, `priority` 0..255 (default 128) |
| `audio::stop(v)`, `set_paused(v, bool)` | stop (no event), pause or resume |
| `audio::set_volume(v, x)`, `set_pan(v, x)`, `set_pitch(v, x)` | change a playing voice |
| `audio::playing(v)` | true from `play()` until it ends, is stopped or replaced (paused counts as playing) |

- A `Voice` is a small value (`{index, generation}`). Once its voice ends, every call with that handle
  does nothing, even if the voice slot plays another sound later.
- **Pan is a balance**: at 0 both speakers play at full volume; +1 silences the left one.
- **Pitch** changes speed and pitch together (2 = one octave up, twice as fast).
- Out-of-range values are clamped, never an error.
- **Voice limit**: `AppConfig::audio.voices` (default 16, at most 22). When every voice is busy, a new
  sound replaces the lowest-priority voice, the oldest one among equal priorities. If every busy voice
  has a *higher* priority, the new sound is dropped: `play()` returns a `{}` voice and the first drop of
  each sound is logged on the `audio` channel.

## Groups and master volume

Every voice belongs to a group (`PlayOptions::group`): `AudioGroup::Effects` (default), `Music`, `Dialogue` or
`Interface` (spec 035: menu and HUD sounds, so a pause menu can pause the effects and keep its clicks; appended, so the
other groups keep their values; `kAudioGroupCount` is 4, it was 3). A voice plays at its volume × its group's volume ×
its group's [duck](#ducking) × the master volume.

| API | |
|-----|-|
| `audio::set_volume(group, x)`, `volume(group)` | the options menu's sliders (0..1, default 1) |
| `audio::set_master_volume(x)`, `master_volume()` | everything |
| `audio::set_paused(group, bool)`, `paused(group)` | e.g. pause effects and dialogue during a pause menu; a voice paused on its own stays paused when its group resumes |
| `audio::available()` | false when there is no audio output (see below) |

## Music

One track at a time — two during a crossfade — **streamed** from the assets while the game runs:
memory doesn't grow with its length (the platform keeps ~0.5 s queued; an Ogg track also needs ~256 KB
for its decoder while it plays). Music plays in `AudioGroup::Music`.

```cpp
nnh::music::play("music/forest", {.fade_in = 1.0f});   // assets/music/forest.ogg, loops by default
nnh::music::crossfade("music/boss", 2.0f);              // forest fades out while boss fades in
nnh::music::play("music/jingle", {.loop = false});     // MusicFinished when it has played
nnh::music::stop(0.5f);                                 // fade out, no event
```

| API | |
|-----|-|
| `music::play(path, options = {})` | replaces any music at once. `Options`: `loop` (default true), `loop_start`, `volume`, `fade_in` (seconds), `preload` (*experimental*: read the whole file at the start, see below) |
| `music::crossfade(path, seconds, options = {})` | the current track fades out while `path` fades in; without music, a fade-in |
| `music::stop(fade_out = 0)` | stop now or fade out; no `MusicFinished` |
| `music::set_paused(bool)`, `paused()` | also paused while `AudioGroup::Music` is paused |
| `music::set_volume(x)` | the track's own volume (fades and the Music group multiply it) |
| `music::playing()`, `position()` | a current track plays (paused counts); seconds into it |
| `music::stream_stats()`, `reset_stream_stats()` | *experimental* (D74, D75): what the frame loop's streaming of Ogg tracks did since the start or the reset — `whole_fills` (buffers finished whole because the queue was low), `most_in_a_frame` (the most frames one track decoded in a frame), `least_queued` (the fewest frames the platform held when a frame topped a track up; `kNoStreamQueued` before any) — and the reads of streamed tracks on a platform that reads ahead (the 3DS): `ahead_hits` (copied from the read-ahead), `ahead_waits` (of them, those that first waited for its read in flight), `ahead_misses` (read from the file), `slowest_miss_ns` (a miss while the platform reads the same file ahead waits for that read first: up to two reads), and with the byte check `ahead_checked`/`ahead_mismatches`. Every build; for benches |
| `music::set_read_ahead_check(on)` | *experimental* (D75), Debug and Development (Release: nothing): the platform reads each read-ahead hit of the tracks played from then on again from the file and compares (`ahead_checked`, `ahead_mismatches`, must stay 0). Doubles their reads: off by default; the example's read-ahead page (`verify.nnhs`, `suspend.nnhs`) turns it on, its bench off |

- **Loop points**: a looping track restarts at `loop_start` (in frames: samples per channel), so an
  intro plays once. With `loop_start = 0`, an Ogg file's `LOOPSTART` comment tag is used when it has one
  (many music tools write it). The jump is sample-exact and doesn't decode the intro again.
- `position()` wraps at the loop: after the end it continues from the loop point.
- A failed `play`/`crossfade` (missing file, bad loop point…) leaves the current music playing.
- Music formats are those of sounds (WAV or Ogg Vorbis; the build checks them). A WAV's header must fit
  in its first 4 KB.
- Streaming happens in `nnh::frame()`: a frame longer than ~0.5 s (e.g. loading many files) can make the
  music stutter. Load at the start of a scene.
- What streaming costs a frame ([D74](../architecture/decisions.md)): `play()` and `crossfade()` queue three of the
  stream's four buffers (an Ogg track decodes them; a WAV track reads all four; see below). With fewer, the first
  refill would find the queue low and decode a whole buffer in one frame. Then, every frame, an Ogg track decodes a little more than one frame of audio (`ceil(rate / 60 × 1.25)`
  frames: 667 at 32 kHz) into the one buffer it has in progress, instead of a whole 4096-frame buffer every ~8 frames;
  when the queue runs low (under 1.5 buffers) it finishes buffers whole, since a gap in the music is worse than a slow
  frame. A WAV track reads each buffer whole in one read (its cost is the read, not the conversion). The file is read
  in few, large reads: on the 3DS each read call costs milliseconds whatever its size, and the 3DS platform reads asset
  files without stdio's buffer (step 2 of the [streaming review](../reviews/2026-12-09-music-streaming-cost.md)), so
  a small read costs one call too: read whole buffers or windows, not a few bytes at a time. An Ogg track finds its loop point's page when it starts; at the loop it resumes at that page
  and decodes to the loop point a frame's worth at a time (that page's frames are decoded and dropped: up to two pages,
  so the queue may reach the low mark there and finish a buffer whole). A loop to frame 0 doesn't parse the file's
  headers again.
- What `play()` and `crossfade()` read and decode, all in the call (none of it is spread over frames, so call them
  where a slow frame doesn't show, like a scene change; a crossfade's start is such a frame too): the file's size and
  open, an Ogg track's length (its last 16 KB window, one read) and headers, a looping Ogg track's loop page search
  (the file from its first audio page to the loop point, in 16 KB windows), the whole file with `preload`, then three
  buffers (Ogg, about 13 ms each on an Old 3DS at 32 kHz stereo) or four reads (WAV).
- **Read-ahead on the 3DS** ([D75](../architecture/decisions.md)): a streamed track's file is read ahead by a thread
  of the 3DS platform, 32 KB at a time into 64 KB of the `audio` tag per playing track (twice during a crossfade),
  given at `play()` and freed when the track ends. A read that goes on where the last one ended, the loop's wrap
  included, is a copy (~0.1 ms for 16 KB) instead of a 6–10 ms read in the frame; a read elsewhere reads the file as
  before. Nothing changes in the samples, the position or `MusicFinished`. The simulator reads when asked (no thread,
  no memory). The thread starts at the first streamed `play()` and ends with `nnh::shutdown()`.
- `preload` (*experimental*): the whole file is read into memory when the track starts (one read), so nothing is read
  while it plays. It costs the file's size on the heap (tag `audio`) until the track ends, twice during a crossfade
  between two preloaded tracks: worth it for an Ogg track (~15 KB per second at 32 kHz stereo), rarely for a WAV. A hot
  reload of the file preloads the new one. Decoding still happens a frame's worth at a time.
- Fading the music with a scene transition: `music::stop(transition::seconds(transition::timing().out))` when it
  starts, `music::play(..., {.fade_in = ...in...})` from its `on_covered` ([transition.md](transition.md#music)).

### Music from memory

*Experimental (spec 035).* When streaming costs too much (on an Old 3DS, decoding an Ogg track every frame can cost
frames; see [Costs](#costs)), load the track once as a `Sound` and play it through the same calls:

```cpp
nnh::Sound track = std::move(nnh::load_sound("music/stage1").value()); // in a loading screen: decoded once
nnh::music::play(track, {.fade_in = 0.5f});           // loops at its LOOPSTART tag, like the streamed track
nnh::music::crossfade("music/boss", 2.0f);             // from memory to streamed (and back) crossfades too
```

| API | |
|-----|-|
| `music::play(sound, options = {})`, `music::crossfade(sound, seconds, options = {})` | every `Options` field and every query (`position()`, `playing()`, `stop(fade)`, pause, volume, the `Music` group and its duck, `MusicFinished`) as for a streamed track |

- The samples are copied into the same stream buffers a streamed track fills (one `memcpy` of a buffer every ~0.13 s
  at 32 kHz): no file is read and nothing is decoded while it plays. Loop points, crossfades and `position()` are the
  streamed code, so both behave the same.
- `loop_start = 0` uses the `LOOPSTART` tag the Sound's Ogg file had.
- The game keeps the `Sound` alive. Resetting it (or destroying it) stops its music at once, with no `MusicFinished`.
- The 4 MiB limit of `load_sound` applies: a stereo 32 kHz track up to about 32 s, a mono one about 65 s.
- Hot reload: a reloaded `Sound` playing as music goes on at the same sample in the new samples (at the loop point when
  they are shorter), with no event, as a reloaded streamed file does.
- Errors: `InvalidArgument` (an invalid `Sound`, a loop point past the end), `Unsupported` before `nnh::init()`. A
  failed call leaves the current music playing.

## Ducking

*Experimental (spec 035).* A **duck** lowers a whole group for a while — the music and the effects while someone
speaks — without touching the group's volume, which belongs to the player's options screen. A voice plays at voice ×
group × **duck** × master; `audio::volume(group)` never sees the duck.

```cpp
// Once (a level's setup): while a Dialogue voice plays, Music goes down to 0.3 and Effects to 0.5.
nnh::audio::duck_while(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Music, {.level = 0.3f});
nnh::audio::duck_while(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Effects, {.level = 0.5f});
// Or by hand (a cutscene):
nnh::audio::duck(nnh::AudioGroup::Music, {.level = 0.2f, .attack = 0.5f, .hold = 0.0f, .release = 1.0f});
nnh::audio::release_duck(nnh::AudioGroup::Music);
```

| API | |
|-----|-|
| `audio::duck(group, Duck)` | down to `level` over `attack`, and stays there until `release_duck(group)` |
| `audio::release_duck(group)` | after `hold`, back to 1 over `release` |
| `audio::duck_level(group)` | the factor the group plays at now (0..1; 1 when nothing ducks it) |
| `audio::duck_while(sounding, target, Duck)` | a rule: while any voice of `sounding` plays, duck `target`. At most `kMaxDuckRules` (4); a rule for the same pair replaces it. Errors: `LimitReached`, `InvalidArgument` (a group can't duck itself), `Unsupported` before `init()` |
| `audio::stop_ducking(sounding, target)` | removes the pair's rule; its duck releases as the rule asked |

`Duck`: `level` (0.3), `attack` (0.15 s), `hold` (0.5 s), `release` (0.5 s); out-of-range levels are clamped.

- **Whole frames.** Times are seconds turned into whole 60 Hz frames when the call is made (`round(seconds × 60)`, at
  most an hour); the duck moves once per `nnh::frame()`, landing exactly on its level on its last frame, never past
  it. A call during frame N is seen by the step of frame N + 1: an attack of 12 frames reads its level 12 frames later.
- **No jumps.** A new request starts from the current value. A rule whose group starts sounding again during its hold
  or release goes back down from where it is: two lines of a conversation within `hold` never let the music rise.
- **Holds.** After the last line, the duck stays down for `hold`, then comes back over `release`: 1 again exactly
  hold + release frames after the frame the last voice ended.
- **Several ducks on one group**: the lowest wins (the manual duck and every rule that targets it).
- A rule's group *sounds* while any live, unpaused voice of it plays (its own pause or its group's): pausing the
  speech releases the duck. Music tracks are not voices, so a rule can't have `Music` as its sounding group.
- Music ducks too: its streams (and a track from memory) follow the Music group's duck.
- Under the debug pause (spec 030) ducks and fades hold with the audio and go on from the same value.

## Fades and position

*Experimental (spec 035).* A voice's own volume can move by itself, so a looping ambience or a music-like sound fades
out over a scene transition (while no scene updates):

| API | |
|-----|-|
| `audio::fade(voice, volume, seconds)` | the voice's volume moves to `volume` (0..1) in whole frames, from the next `nnh::frame()`; 0 s: at once |
| `audio::fade_out(voice, seconds)` | to 0, then the voice stops — no `SoundFinished`, like `stop()` |
| `audio::position(voice)` | seconds of the clip it has played (a looping voice wraps); 0 for a stale handle |

- Fades run once per `nnh::frame()`, **also during a scene transition**; they wait while the voice or its group is
  paused, and under the debug pause.
- A later `set_volume()` or `fade()` on the voice replaces a fade (and a `fade_out`'s stop). A stale handle does nothing.
- A negative or non-finite time asserts in Debug and Development and counts as 0 in Release.
- `position()` follows the audio output (the DSP's sample position on the 3DS, the simulator's mixer cursor; the clock
  × pitch without output). It is for presentation (a subtitle, a meter), **not** part of the "same bits on PC and
  3DS" promise.
- A pause reaches the output at the DSP's next audio frame on the 3DS (about 5 ms each): a voice paused by
  `set_paused()` plays on for up to about 10 ms (10 ms on the Old 3DS in spec 035's console run), and `position()`
  read in the frame of the call is that much early. A few frames later it has landed, and the position holds until the
  resume.

## One voice at a time: SoundChannel

*Experimental (spec 035).* A `SoundChannel` is a small value the game owns that plays at most one voice — radio
chatter, a narrator, an announcer: a new line replaces the one speaking.

```cpp
nnh::SoundChannel radio({.cut_fade = 0.03f});  // Dialogue group, priority 192, a 30 ms cut
radio.play(line1);
// ... later, line1 still speaking:
radio.play(line2);                             // line1 fades out over 30 ms, quietly; line2 plays
```

| API | |
|-----|-|
| `SoundChannel(Options)` | `group` (Dialogue), `priority` (192), `cut_fade` (seconds a replaced voice fades out over; 0 cuts at once) |
| `Voice play(sound, PlayOptions = {})` | plays with the channel's group and priority, replacing its voice; on a paused channel it starts paused; `{}` if dropped (every voice busy) |
| `stop()`, `set_paused(bool)`, `paused()` | act on its voice; the pause also holds the next voice |
| `playing()`, `voice()`, `position()` | its voice is live (paused counts); the voice or `{}`; `audio::position(voice())` |

- A replaced voice publishes no `SoundFinished` (with a cut fade, not even if it reaches its end during the fade; its
  handle stays live until the fade ends). On a paused channel the replaced voice is cut at once: it is silent, so
  there is nothing to fade. `cut_fade` is a time like any other: negative or NaN asserts in Debug/Development and
  cuts at once in Release. A voice that plays to its end publishes `SoundFinished` as usual: playing
  lines one after the other is "on `SoundFinished` for the line's voice, play the next".
- Destroying the channel doesn't stop its voice. ("Channel" here is never a file's mono/stereo channel count.)

## A sound's facts without loading it

*Experimental (spec 035).* Subtitles, budgets and loading screens need a clip's length and size before (or without)
loading it:

```cpp
auto facts = nnh::audio::sound_info("speech/intro");          // by asset path: no audio output or sound slot needed
if (facts && !facts.value().fits()) NNH_LOG_WARN(game, "intro: %zu bytes: play it as music", facts.value().bytes);
auto in_a_host_test = nnh::audio::sound_info(bytes, size);    // over a file's bytes: also before nnh::init()
```

`SoundInfo`: `frames` (samples per channel), `rate` (Hz), `channels` (1 or 2), `bytes` (what `load_sound` takes:
frames × channels × 2), `seconds`, and `fits()` (`bytes` ≤ `kMaxSoundBytes`).

- It reads a bounded part of the file: a WAV's RIFF and chunk headers (at most 64 chunks), an Ogg Vorbis file's first
  page and its last page (within 65,307 bytes of the end). Nothing is decoded, nothing is allocated (a 4 KiB static
  buffer, linked only by games that call it).
- A damaged file answers `Corrupted`, never a guess: a cut-off file (no end-of-stream page, a `data` chunk past the
  end), a bad Ogg checksum. Neither WAV nor Ogg, or a format `load_sound` refuses: `Unsupported`. By path also
  `NotFound`, `InvalidArgument`, and `Unsupported` before `nnh::init()`.
- For every valid file the facts equal what `load_sound` reports (fuzzed: the `sound_facts` target).

## Costs

The numbers a game weighs (spec 035 AC-12, AC-13). Each comes from a bench case of the example, run with
`nnh run audio --script examples/audio/tests/bench.nnhs` (six cases of 600 frames with three looping voices:
`mix` = the track from memory with both ducks always moving, then streamed Ogg 32 kHz, the same Ogg preloaded
(decoding without reads), WAV 32 kHz, Ogg 16 kHz, and the track from memory with still ducks). `mix` is the
`"audio mix"` profile scope (ducks, fades, rules, channels) and `music` the `"audio music"` scope (streaming or
copying), per frame. Each case also logs an `audio parts:` line (the `audio read`, `audio decode` and `audio seek`
scopes, with the frame of each worst) and an `audio fills:` line (`music::stream_stats()`: whole-buffer fills of a low
queue and the first one's frame, the fewest frames queued, the most frames decoded in one frame and where, and the
worst frame of decoding without its reads and seeks), an `audio ahead:` line (D75, `music::stream_stats()`: reads
copied from the read-ahead, those that waited for its read, reads that went to the file and the slowest; all 0 in
the simulator), and the bench starts with `audio io:`, one whole-file read of the WAV. Lost frames are spec 038's [`profile::FrameMeter`](profile.md) over the case (each frame rounded to whole
display slots: `lost` = refreshes without a new picture, `stalls` = frames of 3 slots or more); `avg` and `worst` are
the raw frame times.

The bench judges every case in Development builds (D74, D75). The targets were set from the Old 3DS XL run of
2026-12-09 and accepted by the maintainer ([review](../reviews/2026-12-09-music-streaming-cost.md)). The cases that
read the card while they play were reported only until the read-ahead thread (D75, step 6 of the plan): one read
call costs 6–10 ms on the 3DS. With it their reads are copies, so they are judged like the preloaded case: an Ogg
case's music worst is its decoding (one or two packets, up to ~8 ms at 32 kHz stereo, so the plan's 4 ms is out of
reach without moving decoding off the frame) and the WAV case's a 16 KB copy (2 ms, the plan's line between a copy
and a read). The console run of 2026-12-09 (D75) confirmed them: every case 0 slots lost.

| Case | Slots lost (per 600 frames) | `audio music` worst frame | `audio seek` worst frame | Loops |
|------|----------------------------:|---------------------------|--------------------------|-------|
| `mix`, `memory` | 0 | — | — | — |
| `stream ogg 32k preloaded` | ≤ 1 | ≤ 8.5 ms | ≤ 5 ms | yes |
| `stream ogg 32k`, `stream ogg 16k` | ≤ 1 | ≤ 8.5 ms | ≤ 5 ms | yes |
| `stream wav 32k` | ≤ 1 | ≤ 2 ms | ≤ 5 ms | yes |

A streamed case runs on until its track has looped once (`stream ogg 32k` loops after 10.7 s, about 645 frames), at
most three times its frame count, and fails if it never loops; its `audio bench:` line ends with the loop's frame.

| Case (bench line) | Old 3DS XL (Development, 2026-12-09, D75 read-ahead) | Before D75 (same console, commit `0472c5d`) | PC simulator (Debug, 2026-12-07) |
|-------------------|------------------------------------------------------|---------------------------------------------|----------------------------------|
| ducks, fades, rules (`mix`, `mix` column) | 24.4 µs (target < 0.05 ms); 0 slots lost of 598 | 25.6 µs; 0 lost of 598 | 3.2 µs |
| streamed Ogg 32 kHz stereo (`stream ogg 32k`, `music`) | 2.32 ms a frame, worst frame 7.81 ms (decoding: 7.78; reads 0.01 avg, 0.46 worst); 0 slots lost of 638; read-ahead 10 hits, 0 misses | 2.49 ms, worst 15.4 ms (a window read + a packet); 7 lost of 631 | 146 µs, worst frame 0.73 ms (2026-12-09, D74; was 2.13) |
| the same Ogg preloaded (`stream ogg 32k preloaded`, `music`) | worst frame 7.81 ms; 0 slots lost of 637 | 2.32 ms, worst 7.8 ms; 0 lost of 638 | 143 µs, worst frame 0.74 ms (2026-12-09) |
| streamed WAV 32 kHz stereo (`stream wav 32k`, `music`) | 74.4 µs a frame, worst frame 0.94 ms (reads 0.03 avg, 0.39 worst: copies); 0 slots lost of 598; read-ahead 79 hits, 0 misses | 0.93 ms, worst 11.5 ms (one read); 1 lost of 598 | 10 µs, worst frame 0.11 ms (2026-12-09; was 0.31) |
| streamed Ogg 16 kHz stereo (`stream ogg 16k`, `music`) | 1.10 ms a frame, worst frame 2.81 ms (decoding 2.78); 0 slots lost of 598; read-ahead 4 hits, 0 misses | 1.15 ms, worst 11.3 ms; 2 lost of 598 | 78 µs, worst frame 0.32 ms (2026-12-09; was 1.94, its loop seek 1.09 → 0.07) |
| track from memory, 32 kHz stereo (`memory`, `music`) | 64.7 µs; 0 slots lost of 598 | 62.5 µs; 0 lost of 598 | 3 µs |

The console columns are the runs of 2026-12-09: before D75 (commit `0472c5d`) no case finished a buffer whole (the
low-queue rule never fired), the fewest frames queued stayed above the 6,144 mark and no frame decoded more than its
budget (667 frames at 32 kHz), and the reading cases' worst frames were one read each. With D75's read-ahead (commit
`2ac6dd1f`) every read of those cases was a copy (0 misses, 0 waits) and every case lost 0 slots; what is left of a
streamed Ogg case's worst frame is one or two packets of decoding. The byte check (`verify.nnhs`, run twice) compared
every hit with the file (WAV 59 and 56, Ogg 16 kHz 3 and 3: 0 wrong), and `suspend.nnhs` passed HOME and three lid
closes. What the read-ahead costs: 64 KB of the `audio` tag per streamed track while it plays, one thread
(16 KB stack, created once) and on the 3DS ~0.1 ms of copying per 16 KB read in the frame; the thread's own reads
run while the main thread works or waits for the display.

What memory saves: a track from memory costs its decoded size (`sound_info(path).bytes`; the example's 12 s stereo
32 kHz track takes 1,536,000 bytes) instead of an Ogg decoder's ~256 KB while it plays. The first game's evidence on
an Old 3DS XL (spec 035, constraint II): streamed Ogg 32 kHz missed 98 vsyncs in 600 frames, WAV 32 kHz 220, Ogg
16 kHz 93; the same stage ran at 60 Hz with its three tracks in memory. On the console the bench still
fails: its judged `mix` and `memory` cases miss 1 frame of 600, and streamed music cost milliseconds a frame there
(the [streaming review](../reviews/2026-12-09-music-streaming-cost.md)). D74 (fewer reads, a frame's worth of decoding
per frame) is in; the streamed rows and the budgets wait for its console run. The first one (2026-12-09, commit
c4a2b3c) counted frames over 17.5 ms as missed, so the jitter of frames averaging 16.71 ms counted too; the bench now
counts lost display slots. That run's worst `audio decode` frames (Ogg 32 kHz 13.93 ms, preloaded 7.77, Ogg 16 kHz
10.66) came away from the loop; the `audio fills:` line tells whether the low-queue rule decoded them.

## Events

| Event | When | Payload |
|-------|------|---------|
| `nnh::SoundFinished` | in `nnh::frame()`, after a voice played to its end (not after `stop()`, `fade_out()`, nor when replaced, by a full mixer or a `SoundChannel`) | `Voice voice` |
| `nnh::MusicFinished` | in `nnh::frame()`, after a track that doesn't loop has played its last frame (not after `stop()`, `play()` replacing it, or a crossfade fading it out) | — |

```cpp
nnh::Subscription s = nnh::events::subscribe<nnh::SoundFinished>([&](const nnh::SoundFinished& e) {
    if (e.voice == intro) start_level();
});
```

## Without audio output

A 3DS without its DSP firmware (`sdmc:/3ds/dspfirm.cdc`, dumped once by the user) or a PC without a
sound device still runs the game: `init()` succeeds, the reason is logged once, `audio::available()` is
false, and everything above keeps working **silently**. Sounds load, voices play and end on time (by the
clock), music keeps time (its `position()` advances, loops wrap) and `SoundFinished`/`MusicFinished`
are published as usual. Ducks, rules, fades and channels advance as they would with output, `position()` follows the
clock, and `sound_info()` reads files. Games need no special case.

## Capacities and errors

`AppConfig::audio`: `.voices` (1–22, default 16) and `.max_sounds` (sounds loaded at once, default 128,
about 40 bytes each).

| `ErrorCode` (`load_sound`, `music::play`) | When |
|----------------------------|------|
| `NotFound` | no `.wav` or `.ogg` with that path in the assets |
| `InvalidArgument` | the path breaks the [asset path rules](assets.md#paths), or is null; a `loop_start` past the end |
| `Unsupported` | another encoding, bit depth, channel count or rate; or called before `nnh::init()` |
| `Corrupted` | the file is damaged |
| `LimitReached` | `max_sounds` are loaded, or the decoded sound is over `kMaxSoundBytes` (the message gives both sizes: `4194308 B > limit 4194304 B: "sfx/huge"`) |
| `OutOfMemory` | no memory to decode or for the samples |

## Hot reload (spec 031)

In a Debug/Development game under `nnh run`, saving a `.wav`/`.ogg` that a `Sound` was loaded from reloads it at the start
of a frame: the same `Sound` handle now has the new samples (`duration()` too), the voices playing it stop in that frame —
each with its `SoundFinished` — and the next `audio::play` uses the new samples. The old platform samples are freed at the
next batch or at shutdown. A file that doesn't decode refuses the whole batch and the old sound stays.

Music playing from a reloaded file goes on in the new file from the sample it had reached (from the loop start, or it
ends, when the new file is shorter); what is already queued in the platform's buffers (a fraction of a second) plays out
first; `music::position()`, the volume and a fade or crossfade go on unchanged. The new file is checked at prepare (its
header and the track's loop point): one that isn't a valid track refuses the batch and the old track plays on. A
crossfade's outgoing track reloads the same way. A `Sound` playing as [music from memory](#music-from-memory) follows
music's rule, not the voices': it goes on at the same sample in the new samples, with no event (spec 035 Q10). See
[assets.md](assets.md#hot-reload).
