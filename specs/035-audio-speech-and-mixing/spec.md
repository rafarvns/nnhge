# Spec 035: Audio for speech and mixing

Status: **part A implemented; console: `speech.nnhs` passed on the Old 3DS XL (2026-12-09); the bench (`bench.nnhs`: AC-12's 60 Hz verdict, AC-13's streamed-music costs) pending** (2026-12-07: built, independently
[reviewed](../../docs/reviews/2026-12-07-spec-035.md) and checked on the PC and Linux; the bench's `mix` and `memory`
cases miss 1 frame of 600 on the console and streamed music is being fixed on its own branch); part B (the build side) later. Approved 2026-12-07 (the maintainer approved specs 035–042 together
and delegated the order and the open questions); the twelve open questions decided the same day, with the
[plan](plan.md) (D60, D61) and the [tasks](tasks.md)
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 008](../008-audio/spec.md) (sounds, voices, groups, streamed music, the silent fallback),
[spec 007](../007-assets-and-romfs/spec.md) (the assets folder and the build's checks),
[spec 001](../001-event-bus-and-scenes/spec.md) (events delivered in `nnh::frame()`). Works with
[spec 023](../023-scene-transitions/spec.md) (fades keep running during a transition) and
[spec 014](../014-data-assets/spec.md) (sound references) without needing either. Needed by
[spec 036](../036-dialogue-and-cutscenes/spec.md) (dialogue lines with a voice).
Source: the game-gaps study, [S1](../../docs/plans/2026-12-07-game-gaps.md#s1-audio-for-speech-and-mixing) (entries
G-01 – G-04, G-06, G-07; the first game's feedback entries FB-029, FB-048, FB-049, FB-050). Optional for games
(constitution XI).

## Problem and goal

A game with music, effects and speech needs a mixer that does more than three volumes. The first game on the engine,
a rail shooter with 38 dubbed radio lines, wrote all of the following by hand: it lowers the music and the effects
while someone speaks and brings them back after a pause; it plays one voice line at a time, a new one cutting the one
speaking; it fades its music itself, because it had to play the music from memory; and it converts every audio file
outside the build. Each piece met a trap. The group volume is one number that the options screen owns, so the duck
had to borrow it every frame and give it back on every reset. A voice has no fade, and no scene updates during a
scene transition, so the game's music fade stood still exactly when it was needed (FB-050; found only in review).
Streamed music cost frames on the Old 3DS (FB-048), and the build neither converts audio nor says what a file will
cost (FB-029, FB-049). After this spec a game **ducks groups** without touching the player's volumes, **fades voices**
that the engine advances every frame, plays **speech on a one-at-a-time channel**, plays **music from memory** with
the same loop points and crossfades as streamed music, asks a sound's **length and size without loading it**, and
lets **the build resample, mix down and size-check** its audio.

## User stories

- As a game developer, I want the music and the effects to drop while a character speaks and to come back smoothly
  after the last line, so that speech is heard without my code multiplying volumes every frame.
- As a game developer, I want that drop to leave the volumes of my options screen alone, so that a duck can never
  overwrite or lose the player's setting.
- As a game developer, I want to fade a looping voice out over a scene transition and have it actually fade, so that
  music played as a sound behaves like streamed music.
- As a game developer, I want a channel that plays one clip at a time, where a new clip replaces the old one, with
  pause, stop and "how far is it", so that radio chatter, a narrator or an announcer is one call per line.
- As a game developer, I want interface sounds, speech and gameplay effects in different groups, so that the pause
  menu can stop the effects, keep its own clicks and hold the voice.
- As a game developer targeting the Old 3DS, I want to keep a music track in memory and still use `music::crossfade`
  and loop points, so that I can trade memory for frame time when streaming is too expensive.
- As a game developer, I want to know how long a clip lasts and how much memory it takes before I load it, in the
  game and in host tests, so that subtitles, budgets and loading screens need no hand-kept table.
- As a game developer, I want to drop the audio files I downloaded into `assets/` and have the build bring them to
  the rate and channel count I chose for the console, so that I need no extra tool on my machine.

## Functional requirements

### Part A: the mixer at run time

- **FR-1 A duck factor per group.** Each mixer group gains a **duck** factor from 0 to 1 (1 by default). A voice's
  final volume is voice × group × duck × master. `audio::set_volume(group)` and `audio::volume(group)` keep their
  meaning: the duck never changes what they store or return. The current duck of a group can be read.
- **FR-2 Ducks move over time.** The game asks a group to duck to a level over an **attack** time and to release
  over a **release** time; a **hold** time keeps the duck down after the release is asked (so the breath between two
  lines of a conversation does not pump the music). The engine moves the factor once per `nnh::frame()`, in whole
  frames, with no call from the game in between. A new request starts from the current factor (no jump). Under
  spec 030's pause a duck holds with the audio, like a fade (FR-4).
- **FR-3 Ducking while a group sounds.** A game can state a rule once: "while any voice plays in group S, duck group
  T to level L" with attack, hold and release. The engine applies it from then on; several rules may target one
  group (the lowest level wins). Paused voices do not count as sounding. Rules can be removed. The number of rules
  is fixed and small (open question Q3).
- **FR-4 Fades on a voice.** `fade(voice, volume, time)` moves a voice's own volume to a target, and a variant stops
  the voice when the fade ends (no `SoundFinished`, like `stop()`). The engine advances fades once per
  `nnh::frame()`, **also during a scene transition** and while no scene updates. A paused voice's fade waits with
  it; so do all fades and ducks while spec 030's pause holds the frame, because the audio holds there
  ([live.md](../../docs/api/live.md)), and they go on from the same value when it resumes (open question Q11). A
  stale voice handle does nothing.
- **FR-5 More groups.** A game can put interface sounds, speech and gameplay effects in different groups, each with
  its own volume, pause and duck. Today's three are `Effects`, `Music` and `Dialogue`, so speech has its group; at
  least a group for interface sounds is added. How many more, and whether they are fixed names or game-defined, is
  open question Q1. Existing groups keep their values and behaviour.
- **FR-6 A one-at-a-time channel.** A **channel** is a small value the game owns that plays at most one voice:
  `play(sound, options)` on a channel that is sounding replaces that voice (optionally after a very short fade, so
  the cut does not click); `stop`, `set_paused`, `playing` and `voice()` act on the current one. A channel belongs to
  a group and has a priority, as a voice has. A replaced voice publishes no `SoundFinished`; one that plays to its
  end does. ("Channel" here is never a file's mono or stereo channel, which this spec writes as "channel count";
  the type's name is the plan's.)
- **FR-7 Where a voice is.** The game can ask how many seconds of a voice have played (looping voices wrap). The
  answer is for presentation (a subtitle, a meter): it follows the audio output, so it is documented as **not** part
  of the "same bits on PC and 3DS" promise.
- **FR-8 Music from memory.** A track can be played through the music interface from a `Sound` the game holds, with
  the same options and behaviour as a streamed track: loop points, fade-in, `crossfade` (to and from streamed
  tracks too), `stop(fade)`, pause, volume, `position()`, `playing()`, the `Music` group and `MusicFinished`. The
  game keeps the `Sound` alive while it plays; destroying it stops the music first. No file is read while it plays.
- **FR-9 A sound's facts without loading it.** By asset path, a game can ask a sound's length (seconds and sample
  frames), rate, channel count and **decoded size in bytes**, without decoding it and without a sound slot. It reads
  a bounded part of the file; a damaged file answers an error, never a guess. The same facts are available to a
  program that runs without `nnh::init()` having opened audio output (a game's host tests).
- **FR-10 The limit is a number.** The largest decoded sound is a named constant in bytes in the public header, the
  API page states it in bytes and in seconds at common rates, and `LimitReached` messages give the sound's size and
  the limit.
- **FR-11 Silence and misuse.** Everything above works when `audio::available()` is false: ducks and fades advance,
  channels track their voice, events are published, queries answer. Values out of range are clamped; a negative or
  non-finite time is an assert in Debug/Development and treated as 0 in Release.
- **FR-12 No cost when unused, none per frame on the heap.** A game that uses none of this behaves and performs as
  today. Ducks, fades, rules and channels allocate nothing after `nnh::init()`.

### Part B: the build side

- **FR-13 Conversion per folder.** The game can state, per assets folder (or per file pattern), a **target sample
  rate** and **mono mix-down** for sounds and for music; the build converts the copies it packs and leaves the
  sources alone. A file already at or below the target is packed as it is. The conversion is deterministic (the
  same input gives the same bytes on Windows and Linux) and keeps loop points at the same musical position.
- **FR-14 The build says what audio costs.** For each sound the build can print its rate, channels, length and
  decoded size, and it **fails** for a file `load_sound` would refuse for size, naming the file, its decoded bytes
  and the limit. A file above a rate the game declared as its maximum for a folder is reported.
- **FR-15 Compressed speech in memory (3DS).** A folder can be marked to be kept **compressed in memory** in a
  format the console's sound hardware plays directly, so that long speech costs a fraction of its 16-bit size. The
  game's code does not change (`load_sound`, voices, channels, FR-9's facts all work); the simulator plays the same
  clips. The format and the ratio are open question Q4.
- **FR-16 Lengths for data and tests.** A game needs no hand-kept table of clip lengths: code that runs in the
  game, and a host test that runs without audio output, both get a clip's length from its asset path (FR-9), and
  the number equals the one the build prints (FR-14). Whether the build also writes lengths where data assets or
  generated code can read them is open question Q5.

## Acceptance criteria

- **AC-1** (FR-1, FR-2) Unit tests on the fake platform: after a duck to 0.3 with a 12-frame attack, the group's
  duck reads 0.3 on frame 12 and `audio::volume(group)` still returns the value set before; the platform's voice
  volume equals voice × group × duck × master on each frame; a release with hold 50 and release 40 reaches 1 exactly
  on frame 90 and never overshoots.
- **AC-2** (FR-3) A test states "Dialogue ducks Music to 0.3 and Effects to 0.5", plays two speech voices 30 frames
  apart with a 50-frame hold, and checks that the music's duck never rises between them and is back to 1 a fixed
  number of frames after the second ends; pausing the speech voice releases the duck.
- **AC-3** (FR-4) A test fades a looping voice over 16 frames while a spec 023 transition with a 20-frame *out* runs
  and no scene updates: the voice's volume is 0 and the voice stopped before the covered frame. With spec 030's
  pause held for 100 frames in the middle of a fade and of a duck, both read the same value for those frames and
  end the same number of frames after the resume as without the pause; a fade on a paused voice waits likewise.
- **AC-4** (FR-5) A test pauses the effects group and checks that a voice in the interface group and one in the
  speech group keep playing, each following its own volume.
- **AC-5** (FR-6, FR-7) A test plays three sounds on one channel in three frames: one voice is live, the first two
  handles are stale, exactly one `SoundFinished` arrives (for the third), and `position` grows while it plays and
  stands still while the channel is paused. With the short fade asked for, the replaced voice's volume reaches 0
  over those frames before it stops, and still publishes nothing.
- **AC-6** (FR-8) Tests: a `Sound` played through the music interface loops at its loop point, crossfades with a
  streamed track in both directions, reports `position()` and publishes `MusicFinished` exactly as the streamed
  tests of spec 008 do (the same test bodies run for both sources).
- **AC-7** (FR-9, FR-10) Tests: the facts of every WAV and Ogg fixture in `tests/data/` equal what loading them
  reports; truncated and corrupted fixtures answer `Corrupted`; a new fuzz target feeds the reader arbitrary bytes
  (constitution X). `docs/api/audio.md` states the limit in bytes.
- **AC-8** (FR-11, FR-12) The tests of AC-1 to AC-6 pass with the fake platform's audio output switched off; the
  tests' allocation counter reads 0 across 600 frames of ducks, fades and channel plays; spec 008's existing tests
  and `examples/audio`'s current behaviour are unchanged. A duck level of 1.5 and a fade target of −1 are clamped
  to 1 and 0; a negative and a NaN time assert in a Debug test and act as 0 in a Release one. (FR-16) A host test
  without audio output reads the facts of FR-9, and they equal the lines the build prints for the same fixtures
  (AC-9).
- **AC-9** (FR-13, FR-14) `nnh-assetc` tests with fixtures in `tests/data/`: a 44.1 kHz stereo Ogg and WAV become
  mono at 32 kHz with the expected length (± 1 sample frame) and loop point; a file over the limit fails with
  `file: reason` naming both sizes; a file above its folder's declared maximum rate is reported by name; the
  printed line of a fixture carries its rate, channel count, length and decoded bytes; the output bytes are equal
  on Windows and on the Linux build VM. The converter reads its inputs through the bounded WAV and Ogg readers
  the fuzz targets already cover, and those targets run clean with its new paths (constitution X).
- **AC-10** (FR-15) With a speech folder marked compressed, `examples/audio` plays the same lines in the simulator
  and on the console, and the example logs the memory the clips take: at most the fraction Q4 fixes. On the fake
  platform a compressed clip answers the same facts (FR-9) and plays through voices and channels like a 16-bit
  one (AC-5's test body runs for both).
- **AC-11** `examples/audio` gains a speech page: a looping track from memory, three voice lines on a channel that
  the example itself plays one after the other (each when the one before publishes `SoundFinished`; a queue is
  spec 036's), the music and effects ducking under them, a pause that holds the voice, and a scene transition that
  fades the track. A script `examples/audio/tests/speech.nnhs` checks the duck values and the channel's state
  through log lines, in the simulator and on the console (`nnh: PASS`).
- **AC-12** (console) On the Old 3DS XL, the example's 60 Hz verdict passes with the in-memory track, three voices
  and both ducks moving; the ducks, fades and channels together cost under 0.05 ms per frame (a target; the budget
  is set from the console run). The maintainer judges by ear, yes or no: the duck is smooth, the cut between two
  lines does not click.
- **AC-13** `docs/api/audio.md` documents all of it, and gains the measured cost of streamed music on the Old 3DS
  per format beside the memory it saves (the numbers under constraint II, re-measured with the example). Each
  number names the example's bench case that gives it, runnable with one `nnh run ... --script` line, and its
  date (the rule of [spec 038](../038-measuring-a-frame/spec.md) FR-16, kept here whether or not that spec is
  built first).

## Non-goals

- **Making streamed music cheaper** (decoding off the frame, in slices, or on the second core). It is a performance
  fix with a console measurement and needs no API; it is tracked with FB-048 and can land before or after this spec
  (open question Q6).
- Effects (reverb, filters, a radio effect), 3D positional audio, more than one music track beyond a crossfade.
- Loudness normalisation, noise removal or any editing of the game's audio: a guide can name the usual steps.
- Slowing audio down with the game's slow motion, or any audio clock tied to game time.
- Text, subtitles and the queue of lines: that is [spec 036](../036-dialogue-and-cutscenes/spec.md).
- Changing what existing calls do, or the stored options of any game.

## Constraints

- **I (same code everywhere)**: one API on the PC and the 3DS, no platform `#ifdef` in the public header; FR-15's
  format is a build and platform matter the game never sees.
- **II (the 3DS is the constraint)**: evidence from the first game on an Old 3DS XL. Streamed music over a frame of
  about 10 ms of CPU and GPU: Ogg 32 kHz lost 98 LCD slots and had 4 stalls in 600 frames, WAV 32 kHz 220 and 107
  (worst 59.55 ms), Ogg 16 kHz 93 and 2; the whole stage replay had 1,703 frames over 25 ms (worst 116.5 ms) with
  the streamed track and `60 Hz PASS worst 17.9 ms`, 0 stalls in 23,679 frames, with the three tracks in memory
  (≈ 6.2 MB of the 32 MB linear heap; a 38.4 s track loads in 286 ms as WAV and 2,599 ms as Ogg). 38 speech lines
  take 9.6 MB decoded at 16 kHz mono (13.2 MB at 22.05 kHz, which left the flight at 29.9 of 32 MB). Any new state
  is fixed-size and small.
- **III**: `<nnh/audio.hpp>` stays light (no new heavy include); the converter's work is cached by the build like
  other assets and keeps the build-time budgets.
- **IV**: no new coupling; `SoundFinished` and `MusicFinished` remain the only events unless the plan shows a need.
- **V**: no exceptions, no RTTI, no heap allocation per frame, no `virtual` per voice.
- **VI**: mixer logic is unit-tested first on the fake platform; output is verified by the example and on the 3DS.
- **VIII**: header comments, `docs/api/audio.md`, the assets page and `examples/audio` change with the code.
- **IX**: FR-15's encoder and decoder must come from compatible, attributed sources; no Nintendo SDK code or tools.
- **X**: FR-9's reader and the converter are bounded and fuzz-tested.
- **XI**: every part is optional; a game that calls none of it links none of the new converter behaviour.
- **XII (stability)**: `<nnh/audio.hpp>` is a stable header. Everything here is **additive** (new functions, new
  enumerators, trailing members with defaults, new `nnh_add_game()` keywords). The header's additions are **born
  experimental**: the header becomes "stable with experimental parts" on the stability page until a minor release
  promotes it. A new group changes the value of the public constant `kAudioGroupCount`. Part B's keywords are
  another matter: the stability page has an experimental class for parts of headers only, so a new
  `nnh_add_game()` keyword is stable from the release that ships it (open question Q12).

## Open questions

All twelve were decided on 2026-12-07: the maintainer delegated them with the approval. Each answer is the spec's
own recommendation where it had one, else the smallest choice that satisfies the requirements. The design behind
them is in [plan.md](plan.md) (D60, D61); the answers he may want to revisit are gathered under "For the
maintainer" below.

- [x] **Q1 Groups.** One or two more fixed groups (`Interface`, and perhaps one for ambience), or a small number of
  game-defined groups (for example 8, named by the game's own enum)? Recommendation: fixed names; simpler to
  document and to save in options. Note that the first game put its menu sounds in `Dialogue` because effects were
  paused and ducked. Two limits on the names: `Dialogue` already is the speech group, and `Voice` is the type of
  a playing instance, so a group cannot be called that. A game that sized an array by `kAudioGroupCount` gets the
  new size when it is rebuilt.
  **Decided (2026-12-07, delegated by the maintainer):** fixed names, and one more group:
  `AudioGroup::Interface`, appended after `Dialogue` (value 3), so `kAudioGroupCount` becomes 4 and the stored
  values of the three groups do not move. Why: the recommendation, and the smallest set that satisfies FR-5 (the
  evidence asks for an interface group; speech already has `Dialogue`). An ambience group is one more enumerator
  later, an additive change.
- [x] **Q2 One spec or two.** Part B (the build side) is separable and touches `nnh-assetc` and `nnh_add_game()`,
  not the mixer. Keep it here, or move it to its own spec after this one? Recommendation: one spec, two parts with
  their own console runs, as spec 026 did.
  **Decided (2026-12-07, delegated by the maintainer):** one spec, two parts. Part A (FR-1 to FR-12 and FR-16, which
  FR-9 serves) is built now; part B (FR-13 to FR-15) later, with its own console run. Why: the recommendation; part
  A is the mixer the next spec (036) needs, and part B waits for Q4's console spike.
- [x] **Q3 Duck rules or game-driven only.** FR-3's rules ("while S sounds, duck T") or only FR-2 (the game calls
  duck and release itself, for example from spec 036)? Recommendation: both; rules are what most games want, and a
  limit of 4 rules.
  **Decided (2026-12-07, delegated by the maintainer):** both, at most `kMaxDuckRules = 4` rules. A rule is named by
  its pair of groups (adding a rule for a pair that has one replaces it; removing names the pair), so there is no
  handle to keep. A rule's source counts voices only (the music tracks are not voices). Why: the recommendation;
  naming by pair is the smallest interface that lets a rule be removed.
- [x] **Q4 The compressed format.** IMA ADPCM, the console's native ADPCM, or keeping Ogg and decoding at play time
  on a voice? What ratio is the target (about 4:1 would bring the first game's speech from 9.6 MB to about 2.4 MB)?
  Needs a console spike before the plan.
  **Decided (2026-12-07, delegated by the maintainer; part B):** the console's native format, DSP-ADPCM, mono (the
  only ADPCM layout libctru's `ndsp` plays: `NDSP_FORMAT_MONO_ADPCM`): 8 bytes per 14 sample frames, so 0.29 of the
  16-bit size (the first game's 9.6 MB of speech would take about 2.7 MB); the target in AC-10 is "at most 0.3". A
  compressed folder is mixed down to mono. The encoder is written for the engine (zlib) from the format's public
  description, and core's decoder is shared by the simulator, the fake platform and FR-9. Why: the hardware decodes
  it for free, which no other format gives the Old 3DS. **The measured fallback:** the code works either way. The
  safe variant comes first: every platform decodes a compressed clip to 16-bit at load (correct everywhere, no
  saving). Playing it natively on the 3DS is a switch in the 3DS platform, turned on only after the console spike
  (`examples/audio/tests/adpcm.nnhs`: loops, pitch, pause and a long clip, judged yes or no) passes.
- [x] **Q5 Lengths at build time.** Is FR-9 enough, or should a `SoundRef` in a data asset carry its length, or the
  build generate a table? The first game needed lengths in pure code that runs in host tests without the engine.
  **Decided (2026-12-07, delegated by the maintainer):** FR-9 is enough, in two forms: `audio::sound_info(path)`
  through the assets (no audio output or sound slot needed) and `audio::sound_info(bytes, size)`, a pure function
  over a file's bytes that a host test calls without `nnh::init()`. No length in data assets, no generated table.
  Why: the smallest answer to FR-16; a length stored by the build could disagree with the file a hot reload brings.
- [x] **Q6 The streaming fix.** Part of this spec (as a requirement with a console target), or a separate fix?
  **Decided (2026-12-07, delegated by the maintainer):** a separate fix, tracked with FB-048 (the non-goal stands).
  This spec only measures today's cost (AC-13). Why: it needs no API, and FR-8 already gives a game the way out.
- [x] **Q7 Units of time.** Seconds as `music::Options::fade_in` uses, or frames as transitions and tweens use?
  Recommendation: seconds in the API for consistency with music, rounded to whole frames and documented.
  **Decided (2026-12-07, delegated by the maintainer):** seconds in the API, turned into whole 60 Hz frames when the
  call is made (`round(seconds × 60)`, at most one hour); every duck and voice fade then moves in whole frames,
  one step per `nnh::frame()`. The existing music fades keep their behaviour (wall-clock seconds, spec 008). Why:
  the recommendation; whole frames make AC-1's exact frame counts and spec 036's timing deterministic.
- [x] **Q8 Music from memory: the shape.** An overload that takes a `Sound`, or an option on `music::play(path)`
  that loads the whole track and owns it? The second is simpler for the game; the first lets it preload.
  **Decided (2026-12-07, delegated by the maintainer):** overloads `music::play(const Sound&, options)` and
  `music::crossfade(const Sound&, seconds, options)`; the `Sound` comes from `load_sound` (so the 4 MB limit of FR-10
  applies) and keeps the `LOOPSTART` tag of its Ogg file. Why: preloading is the point (the first game's Ogg track
  took 2.6 s to decode on the Old 3DS: that belongs in a loading screen), and an overload owns nothing new.
- [x] **Q9 When.** Before `v1.0.0` or in a 1.x minor release? Everything here is additive either way.
  **Decided (2026-12-07, delegated by the maintainer):** part A lands when it is built and checked, whether
  `v1.0.0` is tagged first or not; part B in a later minor release. Nothing waits for the other. Why: additive and
  born experimental, so the timing changes no promise.
- [x] **Q10 Music from memory and hot reload.** Spec 031 stops the voices of a reloaded `Sound` (each with its
  `SoundFinished`) and lets reloaded streamed music go on at the same sample. Which of the two does a `Sound`
  playing as music (FR-8) follow when its file is reloaded?
  **Decided (2026-12-07, delegated by the maintainer):** music's rule: the track goes on at the same sample in the
  new data (at the loop point, or its end, when the new data is shorter), with no event. Why: it plays through the
  music interface, and a game listening for `MusicFinished` must not see a reload as an end.
- [x] **Q11 Fades and ducks under spec 030's pause.** FR-4 is written to agree with what spec 030 documents (the
  audio holds, so fades and ducks hold). The other way (they run on while the frame is held) would change spec
  030's "audio holds". Which one?
  **Decided (2026-12-07, delegated by the maintainer):** they hold, as FR-2 and FR-4 say. Why: spec 030 documents
  "audio holds", and the held ticks never run the audio's frame step, so holding is also what costs nothing.
- [x] **Q12 The class of the build keywords.** The stability page has no experimental class for
  `nnh_add_game()` keywords: are part B's keywords stable from their first release (their spelling is then final
  for 1.x), or does the page gain "experimental keywords"? The same question stands in specs 038, 041 and 042 for
  script commands, `nnh` options and data field kinds; one answer should serve all four.
  **Decided (2026-12-07, delegated by the maintainer):** stable from the release that ships them; the stability page
  gains no new class, and each such addition is named for review in its plan before it lands. The same answer
  serves specs 038, 041 and 042 (spec 037 added no script command). Why: the smallest change to the promise; a class
  for tool surfaces would need its own rules for every tool. Part A adds no keyword, script command or `nnh` option.

## For the maintainer

Decisions taken for you that you may want to look at again (the header's additions stay experimental, so each is
cheap to change):

1. **One new group, `Interface`** (Q1), not an ambience group too; `kAudioGroupCount` becomes 4.
2. **Duck rules are named by their pair of groups** (Q3): `audio::duck_while(Dialogue, Music, {...})` and
   `audio::stop_ducking(Dialogue, Music)`; at most 4.
3. **Times in seconds, moved in whole 60 Hz frames** (Q7); music's own fades stay wall-clock as spec 008 made them.
4. **Music from memory is an overload taking a `Sound`** (Q8), so the 4 MB limit of `load_sound` applies to it (a
   stereo track at 32 kHz up to about 32 s, a mono one about 65 s). Raising the limit is one constant.
5. **A reloaded `Sound` playing as music goes on** like streamed music (Q10).
6. **Part B waits** (Q2, Q9): resampling, mix-down, the build's size report and compressed speech are not built now.
   Its format is DSP-ADPCM mono (Q4), played natively on the 3DS only after a console spike you judge by ear.
7. **New build keywords are stable from their first release** (Q12); the same answer is meant for specs 038, 041
   and 042.
8. **On the console:** `examples/audio/tests/speech.nnhs` passed (Old 3DS XL, 2026-12-09; by ear, a smooth duck and
   no click, is your yes/no). **Still pending:** `bench.nnhs` (its `mix` and `memory` cases miss 1 frame of 600; the
   `"audio mix"` scope measured 25.4 µs) and the streamed-music costs per format, after the streaming fix.
