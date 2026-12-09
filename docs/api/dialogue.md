# dialogue — timed lines, subtitles and cutscenes

Header: `<nnh/dialogue.hpp>` · Spec: [036](../../specs/036-dialogue-and-cutscenes/spec.md) ·
Plan: [036](../../specs/036-dialogue-and-cutscenes/plan.md) · Decisions: D62, D63 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/dialogue`](../../examples/dialogue/main.cpp) · Guide: [dialogue and cutscenes](../guides/dialogue-and-cutscenes.md)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): names and behaviour may change in a minor
release. The text additions it builds on (`TextOptions::first_line`, `line_count`, `max_chars`, `gfx::measure_lines`,
`Ui::set_reveal_chars`) are stable ([text.md](text.md#drawing-part-of-a-text)).

Three parts that work alone:

- **`DialogueQueue`**: lines said one after the other, each shown as long as its voice clip or its length asks, coming
  in letter by letter and playing its voice. A game that draws dialogue its own way uses only the queue.
- **`Cinematic`**: letterbox bars, the game's controls taken away, and an *advance* and a *skip* button, in one value.
- **`dialogue::draw_subtitle`**: a queue's line drawn as pages in a box.

What a cutscene *does* (who moves, what happens on a skip) stays game code.

```cpp
#include <nnh/dialogue.hpp>

nnh::DialogueQueue radio = nnh::DialogueQueue::create({.publish = true}).value();
radio.bind(*this);                                  // in a scene: updated before update(), cleared after on_exit()
radio.say({.text = "Shield at forty percent.", .speaker = "Control", .voice = &line1, .id = 1});
radio.say({.text = "Hold your fire.", .id = 2});    // no voice: timed from its length
radio.cut({.text = "Shield critical!", .id = 3});   // now: ends line 1, drops line 2
if (nnh::input::pressed(nnh::Button::A)) radio.advance();
nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 172, 304, 52}, radio);
```

## The line queue

`DialogueQueue::create(desc)` makes one block of memory (tag `dialogue`): `capacity` line records and `text_bytes` for
copied texts. Nothing is allocated after it. With the defaults (16 lines, 512 bytes) the block is about 1.2 KB on the
3DS. Several queues may live side by side (radio chatter and tutorial hints); each has its own settings.

A **line** (`DialogueLine`) has a `text`, an optional `speaker`, an optional `voice` (a loaded `Sound`, borrowed), an
optional explicit `duration`, a game `id` and `show_whole`. A text or speaker is a `DialogueText`:

| Form | Meaning |
|------|---------|
| `"Hello"` or `DialogueText::copy(s)` | copied into the queue's text bytes when said (refused when it doesn't fit) |
| `DialogueText::borrow(s)` | the pointer is kept: the string must live until the line ends |
| `DialogueText::key(k)`, `DialogueText::name("intro.1")` | resolved by `DialogueDesc::resolver` **when the line starts** (and again on `refresh()`); `name` hashes with FNV-1a 32, as localization keys |

| Call | Effect |
|------|--------|
| `say(line)` | adds it after the waiting lines; on an idle queue (no breath left) it starts at once. `false`: full, or its copies don't fit (nothing changes, never overwrites) |
| `cut(line)` | ends the shown line (`LineEnd::Cut`), drops the waiting ones, shows `line` now (no breath) |
| `advance()` | the player's skip: a line still coming in shows whole; a whole line ends (`LineEnd::Advanced`), then the breath. `advance_ends_line`: ends at once |
| `clear()` | ends the shown line (`LineEnd::Cleared`), drops the rest: idle at once, no breath |
| `update()` | one 60 Hz frame. Call it once per frame **before** saying lines that frame, or `bind(scene)` |
| `bind(scene)` / `unbind()` | D30: updated right before the scene's `update()`, cleared silently (voice stopped, no events) after its `on_exit()` |
| `set_paused(bool)` | freezes the time, the reveal and the voice (a pause menu) |
| `refresh()` | resolves the shown line's keys again (after a language switch); its time is kept |

Every call's effect is visible to the queries at once: `idle()` (nothing shown, nothing waiting), `showing()`,
`just_started()` (since the last `update()`), `id()`, `text()`, `speaker()` (`""` when none), `waiting()`, `elapsed()`,
`total()` (frames), `visible_chars()`, `text_chars()`, `fully_visible()`.

**Frames.** A line started on frame *f* has `elapsed() == 0` on *f*; each `update()` adds one; it ends in the update
where `elapsed` reaches `total()` (a 110-frame line started on frame 0 ends on frame 110). The **breath** then counts
down in the following updates and the next line starts in the update where it reaches 0. A line said during a breath
waits for it.

### How long a line lasts

In this order (spec 036 FR-3; plan 036, "Timing and reveal"):

1. its `duration`, when > 0;
2. else its voice clip's length, `ceil(sample frames × 60 / rate)`, plus `tail`;
3. else `base + per_char × characters`, at least `min_text`. Characters are code points but spaces (U+0020, U+3000),
   `'\r'` and `'\n'`.

Times are `FrameTime` settings, summed in ticks (4096 per frame) and rounded once to whole frames, so 3.3 frames per
character stay exact. The clip's length comes from the loaded sound (its sample frames and rate), **not** from how far
the audio output has played: a line starts and ends on the same frames on the PC and the 3DS, with or without audio
output, and a sound that isn't loaded counts as no voice.

| Setting | Default | Frames |
|---------|---------|--------|
| `base` | 1.2 s | 72 |
| `per_char` | 55 ms | 3.3 |
| `min_text` | 2.5 s | 150 |
| `tail` | 0.3 s | 18 |
| `breath` | 0.4 s | 24 |
| `reveal_lead` | 0.7 s | 42 |

These are the first game's numbers, which held 38 lines through a whole stage on an Old 3DS XL (spec 036 Q2).

### The reveal

`visible_chars()` counts in the text's own unit (D63): code points but `'\r'` and `'\n'`, **spaces dropped at a wrap
included** (they draw nothing). It needs no layout, so the queue links no text code; `TextOptions::max_chars` and
`Ui::set_reveal_chars` take the same unit.

- `RevealPace::BeforeEnd` (default): a constant pace that shows the whole text `reveal_lead` before the line ends:
  `min(L, ceil(L × (elapsed + 1) / max(1, total − lead)))`. The first character shows on the first frame.
- `RevealPace::Fixed`: `chars_per_frame` (kept in 16.16, exact for 0.5 or 0.25).
- `show_whole`, or a first `advance()`: whole at once.

### Voice

A line with a loaded clip plays it on the queue's own `SoundChannel` ([audio.md](audio.md#one-voice-at-a-time-soundchannel))
when it starts, in `voice_group` (default `AudioGroup::Dialogue`) at `voice_volume` and `voice_priority`. Ending the
line early (`cut`, `advance`, `clear`, a bound scene's exit) stops it; `set_paused` pauses it. Ducking music under
speech is the mixer's work: `audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, ...)`. Under the engine's debug
pause (SELECT + Y), no game frame runs, so the queue waits, and the audio module holds the voice: the subtitle and the
voice stay together. Choosing a clip per language is the game's ([guide](../guides/dialogue-and-cutscenes.md)).

### Events

With `DialogueDesc::publish`, a queue publishes small, trivially copyable events, delivered in the next `nnh::frame()`;
each carries the queue's `tag` so two queues are told apart:

| Event | When |
|-------|------|
| `DialogueLineStarted{tag, id}` | a line starts |
| `DialogueLineEnded{tag, id, reason}` | a line ends: `LineEnd::Finished`, `Advanced`, `Cut` or `Cleared` |
| `DialogueIdle{tag}` | the last line ended (or `clear()` ended something) and nothing waits |

## The cinematic mode

```cpp
nnh::Cinematic mode;                                // a member of the cutscene scene
mode.bind(*this);                                   // the scene's exit ends it at once
mode.begin({.queue = &lines, .skip_hold = 30});     // bars in, the game's controls blocked
if (mode.skip_requested()) { mode.clear_skip(); start_my_skip(); }
mode.draw();                                        // in draw()
mode.end();                                         // bars out, controls back
```

| Option | Default | Meaning |
|--------|---------|---------|
| `bar_height` | 24 | pixels at the top and bottom edges of the top screen |
| `color` | black | the bars' colour |
| `frames_in`, `frames_out` | 20, 20 | whole frames the bars take; 0: at once |
| `ease` | `Ease::QuadOut` | the bars' curve ([tween.md](tween.md)) |
| `bottom` | false | also cover the bottom screen's edges |
| `layer` | 13 | under a UI (14) and a transition (15); drawn in screen pixels (`ignore_camera`) |
| `advance`, `skip` | A, START | button masks (`Button` values or'ed); 0: none |
| `skip_hold` | 0 | frames the skip must be held (0: a press) |
| `queue` | none | the advance button calls its `advance()` |
| `tag` | 0 | carried by the events |

- **Controls.** While active (from `begin()` to `end()`), the game's input reads idle through the engine's block
  ([input.md](input.md#blocking-input)), with a blocker of its own: the game's `input::set_blocked`, a transition and the
  mode never lift one another. Controls held when the mode ends read released until they are released. The mode reads
  its two buttons **below** the block, from the engine's raw buttons (scripted `.nnhs` input included). A button held
  when the mode begins counts only after its release, so the press that started a cutscene doesn't skip it. While the
  debug overlay's live panel has the controls (Debug/Development, [live.md](live.md)), the mode reads neither button,
  and one still held when the panel lets go counts only after its release. A game that remaps controls sets a button to
  0 and calls `advance()` from its own action.
- **Skip is a request.** A press (or a hold of `skip_hold` frames, with `skip_progress()` 0..1 for a prompt) sets
  `skip_requested()` and publishes `CinematicSkipRequested{tag}` once; the game decides what skipping means and calls
  `clear_skip()`. The example covers the screen with a spec 023 `transition::cover` and ends everything while covered.
- **State.** `active()`, `progress()` (the eased bars, 0..1), events `CinematicStarted{tag}` and `CinematicEnded{tag}`
  (once each per `begin`/`end`). `begin()` on an active mode only changes its options.
- **Scenes.** `update()` once per frame, or `bind(scene)`: updated right before the scene's `update()`; the scene's exit
  ends the mode at once (inactive, no bars, the block lifted, `CinematicEnded` published). Destroying an active mode
  lifts its block without an event. A `Cinematic` can't be copied or moved.
- **A pause menu during a cutscene** reads blocked input: end the mode first, or open the menu from the skip request.
- `cinematic::bar_rects(screen, progress, height)` is the pure rectangle function (whole-pixel heights).

## The ready subtitle

`dialogue::draw_subtitle(screen, box, queue, style)` draws the queue's shown line in `box`: the speaker on the first line
(`speaker_color`, `show_speaker`), then the text wrapped at the box's width (or `style.text.wrap_width`) in **pages** of
the rows left. The page shown is the one that holds the last visible character, so pages turn by themselves as the text
comes in and no word moves while it does. When that page is whole and more follow, a small "more" mark (`more_color`)
sits in the box's bottom-right corner. It uses only `gfx::draw_text` with a window and `max_chars`, and
`gfx::fill_rect`; it keeps no state and allocates nothing (a line of at most 32 wrapped lines). A game that wants
another look draws with the same calls ([text.md](text.md#drawing-part-of-a-text)).

## Costs

| What | Cost |
|------|------|
| A queue's block | a header of about 200 bytes on the 3DS + 32 bytes per line + `text_bytes` (defaults: about 1.2 KB) |
| `update()` | O(1); no allocation, no virtual call per line. PC (pc-debug): 0.0001 ms. Old 3DS: 0.0011 ms average, 0.0100 ms worst (8 queues; Old 3DS XL, Development build, 2026-12-08, `examples/dialogue` `tests/bench.nnhs`, line `queue update`); budget: the target, < 0.02 ms |
| `Cinematic` | about 90 bytes inline; `update()` O(1); Old 3DS: 0.0017 ms average, 0.0108 ms worst (8 modes; line `cinematic update`); budget: the target, < 0.02 ms |
| `draw_subtitle` | one `measure_lines` walk + one `draw_text` of the page; PC (pc-debug) 0.016 ms; Old 3DS 0.1339 ms average, 0.2750 ms worst (line `subtitle draw`, reported, not judged) |
| Linking | a game that uses only the queue links no text drawing, subtitle or cinematic code (ctest `dialogue_queue_only_links_no_drawing`) |

The example's bench (`DIALOGUE_DEMO=bench`, `tests/bench.nnhs`) measures them; on the console run of 2026-12-08 it
held 60 Hz (2 late frames of 600) and both updates stayed far under their 0.02 ms targets, which stay as the budgets.

## Errors and misuse

`create()` returns `InvalidArgument` for a capacity outside 1..1024, `text_bytes` outside 0..65536, a time outside
0..1 hour, a `Fixed` pace that isn't > 0 and finite, or a volume outside 0..1; `OutOfMemory` when the block can't be
allocated. Calls on an empty queue (`say`, `cut`, `bind` twice) assert in Debug/Development and are ignored in Release
(an error log). A line whose copies don't fit is refused by `say` (`false`); on `cut`, the queue is then idle. A text
taken from the queue's own `text()` must be borrowed or copied by the game before it is said again.
