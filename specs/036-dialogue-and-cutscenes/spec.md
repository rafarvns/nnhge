# Spec 036: Dialogue lines and cutscene presentation

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open questions); the ten open questions decided the same day, each with its reason below; [plan](plan.md) and [tasks](tasks.md) written (D62, D63); **part A implemented 2026-12-07, console and Linux checks passed, budgets set** (console 2026-12-08; reviewed and checked on Linux the same day: [review](../../docs/reviews/2026-12-07-spec-036.md))
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 005](../005-text-and-builtin-font/spec.md) and
[spec 029](../029-game-fonts-and-localization/spec.md) (text, wrapping, `measure_chars`, string keys),
[spec 003](../003-full-input/spec.md) (`input::set_blocked`), [spec 001](../001-event-bus-and-scenes/spec.md) (events,
scene attachments D30), spec [035](../035-audio-speech-and-mixing/spec.md) (the one-at-a-time channel and the ducks,
for lines with a voice). Works with [spec 028](../028-ui-widgets/spec.md) (a label can show a line),
[spec 023](../023-scene-transitions/spec.md) (a skip can use a cover) and [spec 017](../017-input-actions/spec.md)
without needing them.
Source: the game-gaps study,
[S2](../../docs/plans/2026-12-07-game-gaps.md#s2-dialogue-lines-and-cutscene-presentation) (entries G-08 – G-10, G-12,
G-14). Optional for games (constitution XI).

## Problem and goal

Almost every game shows timed lines of text: a tutorial hint, radio chatter during play, a conversation in a
cutscene. NNHGE has text, a typewriter label and voices, but nothing that says "these lines, one after the other,
each for as long as it takes". The first game on the engine wrote that by hand for its 38 radio transmissions: a
fixed queue with *say*, *cut* and *advance*; a rule for how long a line lasts (its voice clip plus a tail, or 1.2 s
plus 0.055 s per character); a subtitle that comes in letter by letter and is whole shortly before the voice ends;
pages for a text longer than its box, drawn line by line from `measure_chars` so that a word never jumps while it
comes in; and, for its opening, letterbox bars, blocked controls, a button to end the line showing and another to
skip the scene. About 400 lines and their tests, none of them about that game. After this spec a game **queues
lines** and the engine times them, reveals them and plays their voice; **text can be drawn in part** (some lines of
a wrapped text, its first characters) with the layout of the whole; and a **cinematic mode** gives the bars, the
blocked input and the skip and advance controls in one call. What a cutscene *does* stays game code.

## User stories

- As a game developer, I want to queue a few lines and have each stay as long as its voice clip, or as long as its
  length suggests when it has no voice, so that I never time dialogue by hand.
- As a game developer, I want an urgent line to cut the one being shown, so that "shield critical" is not said
  thirty seconds late.
- As a game developer, I want the subtitle to come in letter by letter in step with the voice and to be complete
  before the voice ends, so that reading and listening agree.
- As a game developer, I want the player to end the current line with a button, so that fast readers are not kept
  waiting.
- As a game developer, I want a long text to turn into pages in a small box without words jumping between lines
  while it comes in, so that I can write lines without counting characters.
- As a game developer, I want the lines to pause with my game and to tell me when one starts and ends, so that the
  speaker's portrait, a beep or the next event of a cutscene can follow them.
- As a game developer, I want one call that brings letterbox bars in, takes the controls away from the player's
  ship and gives me "advance" and "skip", so that every cutscene behaves the same.
- As a game developer who draws dialogue in my own way, I want to use only the queue, or only the partial text
  drawing, so that the engine does not decide how my dialogue looks.

## Functional requirements

### The line queue

- **FR-1 A queue the game owns.** A dialogue queue is a value with a fixed capacity chosen when it is made; it
  allocates nothing after that. A **line** is: a text (copied, borrowed, or a key resolved when shown, like spec
  028's text sources), an optional speaker (text or key), an optional voice clip, an optional explicit duration and
  a game-defined id. Several queues may exist (radio and tutorial).
- **FR-2 Say, cut, advance, clear.** `say` adds a line after the waiting ones and answers whether it fitted (a full
  queue refuses, never overwrites). `cut` ends the line being shown, drops the waiting ones and shows the new line
  at once. `advance` is the player's skip of one line (FR-5). `clear` ends everything. All four may be called at any
  point of an update; their effect is visible to queries at once.
- **FR-3 How long a line lasts.** In this order: its explicit duration; else its voice clip's length plus a
  **tail**; else a **base** time plus a time **per character** of its text (code points, spaces not counted). A
  **breath** separates two lines. The four numbers, and a **minimum** for a time from the text (Q2), are settings of
  the queue with documented defaults. Durations are
  whole frames on the frame clock and come from the clip's length, not from how far the audio output is: the same
  line starts and ends on the same frames on the PC and the 3DS, with or without audio output.
- **FR-4 The reveal.** For the line being shown the queue answers how many characters are visible. By default they
  come in at a constant pace such that the whole text is visible a set time before the line ends; a fixed pace in
  characters per frame is the alternative. A line can also be shown whole from its first frame.
- **FR-5 Advancing.** `advance` on a line not yet fully visible shows it whole; on a fully visible line it ends the
  line (the breath still applies before the next). A setting makes it end the line in one step (the two-step form is
  the default: Q3).
- **FR-6 Voice.** A line with a clip plays it on a spec 035 channel when it starts; `cut`, `advance` (ending the
  line) and `clear` stop it; pausing the queue pauses it. The group, volume and priority are settings. Ducking is
  not the queue's work: spec 035's rules do it for the group. A game whose lines have no clips needs no sound loaded.
- **FR-7 Update and pause.** The queue advances by `update()` once per frame, or bound to a scene (D30: updated
  before the scene, cleared after `on_exit`). `set_paused(true)` freezes its time, its reveal and its voice. It
  does not advance while the engine's debug pause (spec 030) holds the game; the audio holds there too, so the
  voice and the subtitle stay together (spec 035 FR-4 and its Q11).
- **FR-8 Queries and events.** Queries: the current line (id, text, speaker), `just_started`, `idle`, how many
  wait, the line's elapsed and total frames, the visible characters. Opt-in bus events, small and trivially
  copyable: a line started (id), a line ended (id and why: finished, advanced, cut, cleared), the queue became idle.
  Each event also carries a number the game gave the queue, so a subscriber tells two queues apart.

### Text drawn in part

- **FR-9 Some lines of a wrapped text.** `gfx::draw_text` can draw only lines N to M of a text wrapped at
  `wrap_width`, positioned as if line N were the first, with the breaks of the whole text. How many lines a text
  wraps into and which line holds a given character can be asked: today `measure_text(utf8, options)` gives the
  wrapped height and `measure_chars` gives each character's line (`TextCaret::line`); the plan adds one cheaper
  direct query, `gfx::measure_lines` (one record per line, no buffer per character). The `max_lines` ellipsis is not applied inside a window (the page
  ends at a line end). The line range is spelled the same way here and for cached text
  ([spec 039](../039-cached-text-and-dynamic-textures/spec.md) FR-9).
- **FR-10 Only the first K characters.** `gfx::draw_text` can draw only the first K characters (code points) of a
  text, each exactly where it would be if the whole text were drawn: no word moves to another line as K grows.
  Combined with FR-9 it draws "the page that holds character K, up to K".
- **FR-11 One layout everywhere.** For the same text, font, width and count, FR-9 and FR-10 draw the pixels spec
  028's label draws while revealing; the label can be driven by a queue (its reveal set from FR-4's count: the
  queue's count, K and the label's reveal are one unit). The unit is the **text's own code points but '\r' and
  '\n'**, spaces dropped at a wrap included (they draw nothing): the queue counts it without a layout, which
  `measure_chars`' count (drawn characters only) would need; the label gains a reveal in this unit (plan 036,
  D63). Built-in font and game fonts, Latin and CJK line breaking, all scales.
- **FR-12 A ready subtitle (optional helper).** One call draws a queue's current line as pages in a rectangle
  (speaker, text, a "more" mark) with a small style value, through the public gfx calls. Games that want another
  look use FR-8 to FR-10 directly (in the engine, linked only when called: Q5).

### Cinematic mode

- **FR-13 Bars.** `begin` brings two opaque bars in from the top and bottom edges of the top screen over a number of
  frames with an easing; `end` takes them out. Height, colour, frames and whether the bottom screen is covered are
  options. The bars are drawn above the game's 2D and 3D and below a scene transition (layer 13 by default, under
  a UI on 14: Q6). A pure function gives the bars' rectangles for a progress value.
- **FR-14 Controls.** While the mode is on, game input reads idle through the engine's blocking (held controls wait
  for their release when it ends, as `input::set_blocked` documents), with a blocker of its own that neither lifts
  nor is lifted by the game's or a transition's. The mode itself reads two controls, configurable, with defaults:
  **advance** (calls `advance` on the queue it was given) and **skip**. Both are buttons (Q10); a game that wants a
  remapped action sets a control to none and calls `advance` itself.
- **FR-15 Skip is a request.** A skip press (or a hold for N frames, with a progress query for a prompt on screen)
  sets a query and publishes one event; the game decides what skipping means. The mode offers nothing that changes
  game state. Scripted input (`.nnhs`) reaches both controls like any button.
- **FR-16 State.** Queries: active, the bars' progress, skip requested. Events: started, ended. Like the queue
  (FR-7), the mode can be bound to a scene (D30): the scene's exit then ends it at once (no bars left, the block
  lifted, "ended" published). Unbound, it lasts until `end`.

### All parts

- **FR-17 Deterministic and free of hidden costs.** Everything runs on the frame clock in integers or libm-free
  arithmetic: the same lines, counts and rectangles on the same frames on the PC and the 3DS. No allocation after a
  queue is made. A game that uses none of it links none of it; the queue alone links no drawing code, and the text
  additions cost nothing to text drawn whole.

## Acceptance criteria

- **AC-1** (FR-1 – FR-3) Unit tests: three lines said in one frame are shown one after the other with the breath
  between them; a line with a 90-frame clip and a 20-frame tail ends on frame 110; a line without a clip lasts base
  plus per-character frames; a line with a clip and an explicit duration lasts the explicit duration; `cut` on
  frame 40 ends line 1 and starts the cut line on frame 40; a full queue refuses `say` and keeps its lines; a line
  given by key shows the text the resolver answers on the frame it starts, not on the frame it was said; two
  queues run side by side without touching each other.
- **AC-2** (FR-4, FR-5) Tests: the visible count is monotonic, reaches the text's length the set time before the
  end, and is the same sequence on every run; the first `advance` shows the line whole, the second ends it; with
  the one-step setting the first ends it.
- **AC-3** (FR-6, FR-7) Tests on the fake platform: the channel plays the clip on the line's first frame, stops on
  `cut`, pauses with the queue; a paused queue keeps the same elapsed frames for 100 frames. The start and end
  frames of AC-1's lines are the same with the fake platform's audio output off (FR-3). A queue bound to a scene
  advances without a call from the scene and is empty after the scene's `on_exit`.
- **AC-4** (FR-8) A test records the events of a scripted conversation (say ×3, advance, cut, clear) and compares
  the sequence of (frame, event, id, reason) with a golden list.
- **AC-5** (FR-9 – FR-11) Tests on recorded draws: drawing lines 2–3 of a wrapped text gives the glyph quads of the
  whole text's lines 2–3 moved up by one line height; drawing K characters gives the first K glyph quads of the
  whole text, unchanged, for every K; a label with the same text, width and reveal records the same quads. Run for
  the built-in font, a baked game font and a CJK string. A window of lines 1–2 of a five-line text with
  `max_lines = 2` records no ellipsis; the line count and the line of each character agree with the recorded
  quads' rows.
- **AC-6** (FR-13 – FR-16) Tests: the bars' rectangles at progress 0, 0.5 and 1; during the mode a game query reads
  no button while the advance and skip controls reach the mode; a button held when the mode ends reads released
  until it is released; a hold-to-skip publishes one event after N frames and none after N − 1; `begin` and `end`
  publish "started" and "ended" once each; a mode bound to a scene is over on the frame that scene exits (not
  active, no bars drawn, game input no longer blocked by it) and has published "ended".
- **AC-7** (FR-12, FR-17) A new `examples/dialogue`: a radio conversation over a moving scene, a paged text drawn by
  the ready subtitle, a cutscene with bars, advance and skip. A self-check mode prints one checksum of every count
  and event over a scripted run, the same on the PC, the Linux VM and the 3DS; the tests' allocation counter reads
  0 while lines play. Screenshots by `DIALOGUE_SHOT=radio|pages|cutscene`. A program that uses only the queue
  links none of the text-drawing or cinematic code (the plan names the check; the linker's map file serves), and
  a text drawn whole records the draws it records today.
- **AC-8** `examples/dialogue/tests/check.nnhs` passes in the simulator and on the console: lines appear by `expect`
  on their start lines, an advance tap ends one early, a skip tap ends the cutscene, the self-check sum matches.
- **AC-9** (console) On the Old 3DS XL the example holds 60 Hz; a queue's `update` costs under 0.02 ms and the
  cinematic mode under 0.02 ms per frame (targets; budgets set from the run). The maintainer judges yes or no: the
  subtitle keeps pace with the voice; the bars and the cut between lines look and sound right.
- **AC-10** New API page `docs/api/dialogue.md`; `text.md`, `fonts.md`, `ui.md` and `input.md` updated; a guide
  section with the two patterns that stay game code: a line triggered once with a cooldown, and "hold to confirm"
  with input actions' `held_frames`.

## Non-goals

- Branching dialogue, choices and conditions (spec 028's `prompt` and lists exist; a dialogue tree is game code).
- A dialogue file format, a scripting language or a timeline for cutscenes: who moves and what happens is the
  game's. Camera paths belong to the 3D motion spec ([042](../042-3d-motion-and-collision/spec.md)).
- Portraits, speaker animation, lip sync, rich text (colour or shake per word), text sounds per letter.
- Choosing a voice clip per language: the game maps a line to a clip (open question Q7).
- Making subtitle text cheaper to draw: that is the cached-text spec
  ([039](../039-cached-text-and-dynamic-textures/spec.md); the first game's transmission box was 94
  glyph quads before it baked it).
- Rules that decide *when* a line is said (cooldowns, "once per stage"): a pattern for the guide.

## Constraints

- **I**: one API on the PC and the 3DS; no platform `#ifdef`; nothing here needs platform work beyond what specs
  005, 029 and 035 already have.
- **II**: a queue of 16 lines with borrowed texts is a few hundred bytes; the evidence for the shape is the first
  game's queue (fixed capacity, no allocation) used for 38 lines through a whole stage on an Old 3DS XL.
- **III**: `<nnh/gfx.hpp>` is included by every game: FR-9 and FR-10 add two plain members and no include to it;
  the new header stays light.
- **IV**: modules talk through public APIs and the bus: the queue calls spec 035's channel, the cinematic mode
  calls the queue; neither reaches into text, UI or audio internals. Events are small and trivially copyable.
- **V**: no exceptions, no RTTI, no heap allocation per frame, no `virtual` per line.
- **VI**: the queue, the reveal, the paging and the bars are pure logic, tested first; pixels by recorded draws,
  screenshots and the 3DS.
- **VII**: one public header per module; the queue, the text window and the cinematic mode are separate concepts
  in separate files.
- **VIII**: header comments, the API pages and the example ship with the code.
- **XI**: three independent parts; none requires the UI, transitions, input actions or localization.
- **XII (stability)**: the queue and the cinematic mode arrive in a **new header, born experimental**. FR-9 and
  FR-10 add trailing members with defaults to `TextOptions` and new functions in `<nnh/gfx.hpp>`, a stable header:
  additive, born stable (Q1).

## Open questions

- [x] **Q1 Headers and classes.** One new header for the queue and the cinematic mode, or two? And are the two
  `TextOptions` members experimental or stable from the start? Recommendation: one header `<nnh/dialogue.hpp>`,
  experimental; the text members stable (they are small and the UI label already behaves this way).
  **Decided (2026-12-07, delegated by the maintainer):** as recommended: one header `<nnh/dialogue.hpp>` (the queue,
  the cinematic mode and the ready subtitle, each in its own source files), experimental. The text additions are born
  stable: three trailing `TextOptions` members (`first_line`, `line_count`, `max_chars`), `gfx::measure_lines` with
  its `TextLine`, and the label's `Ui::set_reveal_chars`. Why: the recommendation; the text additions are plain
  values whose meaning (the whole text's layout, cut) cannot drift, while the queue's shape still has to meet a
  second game.
- [x] **Q2 Default timing.** The first game used base 1.2 s, 0.055 s per character, a tail after the voice and the
  text whole "shortly before" the end. Which defaults does the engine document (and in frames or seconds)?
  **Decided (2026-12-07, delegated by the maintainer):** the first game's measured numbers
  (`operacao-retorno/src/comms/line_time.hpp`), as `FrameTime` settings (a `Duration` or `Frames`, like tweens):
  base 1.2 s (72 frames), 55 ms (3.3 frames) per character, a minimum of 2.5 s (150 frames) for a time from the
  text, a tail of 0.3 s (18 frames) after a voice, a breath of 0.4 s (24 frames), and the text whole 0.7 s (42
  frames) before the line ends, which with the tail is the game's 0.4 s before the voice ends. A line's time is
  summed in `FrameTime` ticks and rounded once to whole frames. Why: these numbers held a whole stage of 38 lines
  on the console; `FrameTime` keeps the fraction of 3.3 frames exact and is the frame-clock type games already use.
- [x] **Q3 Advance in two steps** (show whole, then end) by default, or one?
  **Decided (2026-12-07, delegated by the maintainer):** two steps by default; `advance_ends_line` makes it one. Why:
  a reader who presses while the text comes in wants to read it, not lose it; FR-5 already reads this way.
- [x] **Q4 Does this wait for spec 035?** Lines without voice need nothing from it. Recommendation: part A (queue,
  text, cinematic mode, no voice) can be built first; the voice hook is a small part B after 035.
  **Decided (2026-12-07, delegated by the maintainer):** no wait and no voice part B: spec 035's part A (the
  channel) is built on the branch this spec stacks on, so the voice is built with the queue, in its own source file.
  Why: the reason for the split is gone; lines without a clip still need no sound loaded.
- [x] **Q5 The ready subtitle (FR-12).** In the engine, or only in the example as code to copy?
  **Decided (2026-12-07, delegated by the maintainer):** in the engine, as one function in its own source file
  (`dialogue::draw_subtitle`), stateless: it draws the page that holds the last visible character, as the first
  game did. Why: FR-12 and AC-7 ask for it; one file linked only when called costs a game that draws its own way
  nothing.
- [x] **Q6 The bars' layer** (UI draws on 14, transitions on 15) and whether the bottom screen may be covered. In
  stereo the bars are 2D at screen depth: if [spec 041](../041-stereo-comfort/spec.md) is built, do they take a
  depth of their own, since opaque bars over things that stand in front of the screen are what that spec is about?
  **Decided (2026-12-07, delegated by the maintainer):** layer 13 by default (an option), with `ignore_camera`: under
  a UI on 14 (a subtitle box over the bars stays visible) and a transition on 15. The bottom screen is covered only
  when asked (`bottom`, default off). In stereo the bars stay at screen depth now; spec 041, built after this one,
  gives them its 2D depth option. Why: the smallest choice that keeps the order FR-13 asks for; 041's depth is its
  own work.
- [x] **Q7 Voice per language.** Leave the mapping to the game, or a convention such as `voice/<language>/<key>`
  resolved with the localization module when a line is keyed?
  **Decided (2026-12-07, delegated by the maintainer):** the game's: a line takes the clip the game chose (the
  non-goal stands). Why: a convention would make the queue depend on localization (XI) and on a folder layout no
  game has asked for yet.
- [x] **Q8 Lines from data.** Should the spec define a data-asset shape for a line (text key, voice reference,
  duration, speaker), or leave it to each game's own types? Recommendation: an example type in the guide only.
  **Decided (2026-12-07, delegated by the maintainer):** as recommended: an example type in the guide only. Why: the
  recommendation; data assets already let a game declare it in a few lines.
- [x] **Q9 Skip.** Only a request (FR-15), or should the mode also offer a standard "fade to black and back" through
  spec 023's `cover`?
  **Decided (2026-12-07, delegated by the maintainer):** only a request; the example and the guide show a skip done
  with spec 023's `cover`. Why: the smallest choice; what skipping means is game state (FR-15), and XI forbids
  needing spec 023.
- [x] **Q10 Advance and skip as input actions.** Buttons only, or may a control be an action of spec 017 (so a
  remapped "confirm" also advances)? `input::set_blocked` silences action events too, so the mode would have to
  read the action below the block, and the spec must then not require spec 017 (constitution XI).
  **Decided (2026-12-07, delegated by the maintainer):** buttons only (a mask each; 0 = none), read below the block
  from the engine's raw buttons (scripted input included). A game with remapped controls sets a control to 0 and
  calls `advance()` from its own action. Why: the smallest choice; reading actions below the block would reach into
  spec 017's internals.

## For the maintainer

Decisions taken for you that you may want to look at again (the dialogue header is experimental, so each is cheap
to change; the text additions are the exception):

1. **The text additions are born stable** (Q1): `TextOptions::first_line`, `line_count`, `max_chars`,
   `gfx::measure_lines`, `Ui::set_reveal_chars`. Say so if you would rather mark them experimental.
2. **One reveal unit, the text's own code points** (FR-11): spaces dropped at a wrap count as characters that draw
   nothing. `measure_chars` and the label's `text_cells` keep their drawn-character count; the label gains
   `set_reveal_chars` in the new unit.
3. **The first game's timing as defaults** (Q2), including a 2.5 s minimum the spec did not list.
4. **A cutscene blocks the game's input, a pause menu included**: a game that opens a pause menu during a cutscene
   reads the mode's skip request or ends the mode first (plan 036, risks).
5. **The ready subtitle is in the engine** (Q5) and **the bars sit on layer 13** (Q6).
