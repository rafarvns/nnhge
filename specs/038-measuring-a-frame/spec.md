# Spec 038: Measuring a frame

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open questions); the twelve open questions decided under that delegation when the plan was written (2026-12-08): [plan](plan.md), [tasks](tasks.md), decisions D70 and D71; **part A (the tooling) implemented 2026-12-08, console and Linux checks passed** (console: Old 3DS XL, 2026-12-08 and 2026-12-09); [reviewed](../../docs/reviews/2026-12-07-spec-038.md) and checked on Linux (final pass) the same day; part B (the measured "Costs", a console session) after part A's console run
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 002](../002-core-foundation/spec.md) (profile scopes, memory regions and stats, the debug
overlay, build flavors), [spec 013](../013-console-remote/spec.md) (`.nnhs` scripts and the log connection),
[spec 030](../030-live-values/spec.md) (pause with the held frame drawn again, overlay pages, `set` in scripts),
[spec 026](../026-3d-foundation/spec.md) (`Stats3D`, the model converter). Implements the ROADMAP line "Profiler
overlay, memory tracker" in part.
Source: the game-gaps study, [S4](../../docs/plans/2026-12-07-game-gaps.md#s4-measuring-a-frame) (entries G-27,
G-48 – G-52; the first game's feedback entries FB-006, 007, 021, 023, 025, 026, 038, 047, 055). Development tooling:
Debug and Development builds only, nothing in Release; optional for games (constitution XI).

## Problem and goal

On the Old 3DS a frame's CPU and GPU times add up, and the engine shows only the CPU: profile scopes, a frame time,
a graph. A developer who asks "does this hold 60 Hz, and what does this part cost?" has to build the instruments.
The first game on the engine did, and it is its largest pile of code that is not a game: about 4,700 lines with
scripts. It wrote a frame meter because the engine's example rule (a frame over 25 ms missed its slot) was too
coarse; a **headroom bench** that raises a synthetic load until the frame loses a slot, because two cases with the
same CPU time (10.09 and 10.06 ms) behaved differently and nothing showed why (FB-047); an "X-ray" that hides one
part of a frozen frame at a time; a counter of `operator new`, because the engine's memory stats do not see it
(FB-021); and a showcase scene that logs what each model costs (FB-007). Its budget was planned for seven steps on
numbers from the docs that the console did not confirm (FB-025). After this spec the engine **gives the 60 Hz
verdict**, **finds a frame's headroom**, **shows the GPU's share**, **counts what its stats miss** and **documents
measured costs** that decide a budget, so the next game measures instead of building instruments.

## User stories

- As a game developer, I want one call that tells me whether a stretch of play held 60 Hz on the console, with the
  same rule the engine's examples use, so that I do not copy a meter from an example.
- As a game developer, I want that verdict to behave sensibly in the simulator, so that a script written on a slow
  PC does not fail for a reason that has nothing to do with the console.
- As a game developer, I want to ask "how many milliseconds does this frame still have?" on the console, from a
  script, so that I can put a number on a scene and on the part I am about to add.
- As a game developer, I want to see how much of the frame was the GPU, so that I know whether to cut draws, cut
  pixels or cut logic.
- As a game developer, I want to know that my game calls `new` during play, so that "no allocation per frame" is a
  test and not a hope.
- As a game developer, I want the build to tell me the triangles, vertices, submeshes and bytes of every model, so
  that I can keep a budget without loading each one in a scene of my own.
- As a game developer, I want a "Costs" page with measured numbers for the things that decided the first game's
  budget (the empty frame, a draw, a submesh, a full screen of pixels, the second eye, text), so that my first
  plan is close.

## Functional requirements

### The frame meter and the verdict

- **FR-1 A frame meter.** A public value measures a window of frames from the engine's own frame times: frames
  measured, **slots lost** (display refreshes that passed without a new picture, counted from the clock, not from
  a per-frame threshold), **late frames** (longer than one slot, no picture lost), **stalls** (a frame of several
  slots), the worst and the average frame. It can be started, stopped and reset, and told to leave out the next N
  frames (after a screenshot, a load, a log burst). Its arithmetic is pure and unit-tested with given times.
- **FR-2 The verdict.** The meter answers whether the window held 60 Hz by one documented rule (open question Q2)
  and formats one line with the counts that fits a log line. On a system whose speed says nothing about the console
  (the simulator), the default verdict is "measured only" and passes; a strict mode judges the times as they are.
  Today's rule in `examples/platformer` differs on both counts and this requirement replaces it: there a frame
  over 25 ms missed its slot, a Development build is judged on the console and on the PC alike, and a Debug build
  is "not judged" on either. What becomes of the build flavour is part of open question Q10.
- **FR-3 One copy.** `examples/platformer` and the testing guide use the meter; the example's own copy is removed.

### Headroom

- **FR-4 A headroom probe.** In Debug and Development, the engine can measure the **headroom** of the frame being
  shown: it adds a calibrated busy load at one fixed point of the frame and searches for the largest load at which
  a window of frames still loses no slot. The result is in milliseconds on a stated grid, with the number of
  confirmations, or "inconclusive" when the clock itself is the limit. The difference between two probes is the
  cost of whatever changed between them, CPU and GPU together. (In the engine, or only a documented method: open
  question Q3.)
- **FR-5 Probing a steady frame.** The probe works while the game runs a steady scene and while spec 030's pause
  holds a frame (the held frame is drawn again each frame, so its draw cost is real). With a game's own boolean
  live values that hide parts of its scene, a script can measure each part of a real frame: pause, `set` a part
  off, probe, `set` it on.
- **FR-6 From the game, from `nnh`, from scripts.** The probe is started by a call (the result arrives by query and
  as a log line), by a typed `nnh` command, and by a `.nnhs` command that can also assert a minimum
  (`headroom ... expect >= 2.0`). A script that asserts headroom in the simulator passes as "measured only".
- **FR-7 The busy load is public.** The calibrated load the probe uses can be called by a game's own bench (spend
  about N microseconds of CPU now), in Debug and Development.

### Where the frame went

- **FR-8 The frame's parts.** For the previous frame the engine reports, by query and on the overlay: the time in
  the game's update and draw calls, in the engine's submission, **waiting for the GPU**, and idle until the display
  refresh. Where a system cannot measure a part, a capability query says so and the part reads 0 (the simulator
  does not model the console's GPU). Whether the console can measure the GPU's part at all is open question Q1.
- **FR-9 Engine scopes by name.** The profile scopes the engine records are listed in the profile page (name, what
  each covers, in which builds), and a game can read one scope of the previous frame by name (whether the names
  are promised: open question Q7).
- **FR-10 Submissions in the 3D stats.** `Stats3D` reports the **submissions** of the last frame beside the draws
  recorded: what the GPU received, one per drawn submesh, because each submesh costs what a draw costs. It is the
  same count [spec 040](../040-3d-presentation/spec.md) FR-5 uses for batched billboards (a batch is one
  submission); the field's name is the plan's. (Spec 040 part A added the field, `Stats3D::submissions`; this spec
  adds AC-6's test.)
- **FR-11 A profiler page on the overlay.** The debug overlay gains a page with the frame's parts as a bar, lost
  slots and stalls since the page was opened, `new` calls in the last frame, and memory per region with VRAM
  (now or as a later step: open question Q6).

### What the stats miss

- **FR-12 Counting `operator new`.** In Debug and Development a game can read how many times the global
  `operator new` ran in the last frame and since a mark, and the overlay shows it. How the engine hooks it without
  clashing with a game that replaces `operator new` itself is open question Q4. In Release the query is a constant 0
  and nothing is hooked.
- **FR-13 VRAM that is used.** `region_stats(Vram)` includes the engine's own render targets, under an engine tag,
  so the number is the VRAM in use; the memory page says exactly what each region's stats count and do not count.
  (Counting them, or only documenting that they are outside: open question Q5.)

### What assets cost

- **FR-14 Model numbers from the build.** For every converted model the build reports triangles, vertices,
  submeshes, bytes in memory and the bounding radius, in the build's output or in a report file (open question
  Q8). A model whose submeshes share vertices that the converter duplicates is reported with both counts.

### Measured costs in the docs

- **FR-15 A "Costs" section that decides a budget.** The 3D page states, each with the conditions of its
  measurement (mesh size, screen area, mono or stereo, with or without 2D on top) and with the CPU's and the GPU's
  share apart: the empty frame's floor, a small draw, a submesh, consecutive draws of one mesh, a full screen of
  opaque and of blended pixels in 3D and in 2D, the second eye as a share of the frame, and text and sprites drawn
  over 3D. The 2D and text pages get their own numbers.
- **FR-16 The numbers are reproducible.** Each number of FR-15 comes from a named case of an engine example's bench
  that anyone can run on a console with one `nnh run ... --script` line; the page names the case and the date.
  The other draft specs that add measured costs to the docs (035, 039, 040, 041, 042) follow this rule.

### Release

- **FR-17 The same game code in every build.** Every call of this spec compiles in a Release build, where it does
  nothing and its queries answer zero or "not available", as spec 030's calls are empty inlines there: a game
  does not wrap them in a build check. Nothing is hooked, measured or reachable over the network in Release.
  Whether the frame meter (FR-1) is the exception and still measures there is open question Q11.

## Acceptance criteria

- **AC-1** (FR-1, FR-2) Unit tests with given frame times: 600 frames of 16.7 ms pass; one frame of 34 ms counts
  one lost slot and fails; frames of 17.5 ms that lose no slot count as late and pass; a 100 ms frame is a stall;
  skipped frames are not counted; the line fits the log's message length; on the fake "simulator" system the
  default verdict is "measured only" and the strict mode fails the same window with the 34 ms frame.
- **AC-2** (FR-3) `examples/platformer`'s scripts (`level.nnhs`, `doors.nnhs`, `gate.nnhs`) pass with the engine's
  meter and give, on the console in a Development build, the PASS or FAIL they give today for the same runs. The
  text of the lines is the meter's and may change with the rule (log text is outside the 1.x promise); the
  scripts' `expect` lines change with it in the same commit. The example's own copy of the meter is gone.
- **AC-3** (FR-4 – FR-7) Unit tests drive the probe's search with a simulated frame (a fixed cost plus the load):
  it finds the headroom within one grid step, counts confirmations, and answers "inconclusive" when the simulated
  clock drifts. A script in the simulator runs `headroom` and passes as measured only. Tests of `nnh`'s side:
  the typed command starts a probe and prints its result line; with a strict simulated result of 1.5 ms, the
  script line `headroom ... expect >= 2.0` fails the script (exit 1) and `expect >= 1.0` passes. The busy load
  asked for 500 µs on the fake clock spends 500 µs within its stated tolerance (FR-7).
- **AC-4** (console, FR-4 – FR-6) On the Old 3DS XL, `examples/models` in a new probe mode: the probe of an empty
  frame and of the same frame with a known load of 2 ms differ by 2 ms within one grid step; two runs of the same
  case agree within one grid step; a case takes under 30 s. With the scene held by spec 030's pause and one part
  hidden by a boolean live value (`set`), the script's two probes differ by that part's cost within one grid step,
  the same difference as with the scene running (FR-5).
- **AC-5** (FR-8, FR-9) Tests on the fake platform: the parts add up to the frame time it reports; a named engine
  scope is found and an unknown name answers "not found"; with the fake platform reporting that it cannot measure
  the GPU, the capability query is false and that part reads 0, as in the simulator. On the console, the
  overlay's bar for a fill-heavy case
  shows a larger GPU share than for a draw-heavy case of the same CPU time (a photo or a screenshot).
- **AC-6** (FR-10) A test draws a mesh of four submeshes: draws 1, submissions 4.
- **AC-7** (FR-12) A test program that calls `new` once per frame reads 1 per frame and 600 over 600 frames, in the
  simulator and on the console; a game that replaces `operator new` itself still links and runs.
- **AC-8** (FR-13) On the console with 3D on, `region_stats(Vram)` reads the engine's targets (not 0), and the sum
  per tag equals the region's total.
- **AC-9** (FR-14) Building `examples/models` prints or writes, for each model, numbers equal to
  `Mesh::triangle_count()`, `vertex_count()` and `submesh_count()` at run time (a test compares them). A fixture
  in `tests/data/gltf/` whose two submeshes share vertices is reported with both counts: the vertices in the file
  and the vertices after the converter duplicated them.
- **AC-10** (FR-11) A screenshot of the new overlay page in the simulator and on the console.
- **AC-11** (FR-15, FR-16) `docs/api/gfx3d.md`, `gfx.md`, `text.md`, `profile.md`, `memory.md` and
  `docs/guides/testing-on-the-console.md` are updated; every number in "Costs" names its bench case; a console
  session re-measures them (the first game's numbers, under Constraints, are the starting point to confirm). The
  numbers already in `gfx3d.md`'s "Costs" (a small draw at about 110 µs of frame time, against the first game's
  0.06 ms) are re-measured by the same cases and either replaced or kept with the conditions that explain the
  difference; none stays without its case.
- **AC-12** (FR-17) Everything here costs nothing in Release: an example that calls the meter, the probe, the busy
  load, the frame's parts and the `new` count builds in the Release presets of the PC and the 3DS;
  `scripts/check_release_strings.sh` finds none of this spec's strings, and the Release size of `examples/hello`
  does not grow.

## Non-goals

- The masks that hide parts of a game's scene: they are the game's (FR-5 gives the method).
- GPU time per draw, a capture of GPU commands, or a PC-side profiler window or trace export.
- A sampling profiler, call stacks, or tracking every allocation by call site (a full memory tracker).
- Modelling the console's speed in the simulator.
- Making anything faster: this spec measures. Fill cost and the second eye are the first candidates the numbers
  point at, for later work.
- The cost of streamed music (spec 035) and of text (spec 039), beyond stating them in the docs.

## Constraints

- **I**: one API on the PC and the 3DS; parts a system cannot measure are reached through a capability query, never
  an `#ifdef` in a public header.
- **II**: the numbers that motivate this are from an Old 3DS XL, Development build, stereo unless said. The empty
  frame holds 13.00 ms of synthetic load, so the engine's floor is about 3.7 ms. A small draw costs about 0.06 ms;
  a submesh about 58 µs against 62 µs for a draw; consecutive draws of one mesh save about 13 % of submission. The
  second eye costs 3.50 ms in the heaviest scene (2.25 ms elsewhere). A full-screen blended 2D quad costs 1.00 ms;
  the bottom screen's HUD of about 210 quads 2.25 ms; about 290 characters and 20 sprites over 3D about 2.1 ms of
  CPU, the price of 27 draws. One frame read `13.05 = logic 0.33 + recording 1.67 + submission 3.97 + GPU and
  engine 7.07` ms. The first game's probe used a 0.25 ms grid and about 20 s per case. The meter and the probe hold
  a few hundred bytes.
- **III**: public headers stay light; the tooling adds nothing to a game's build time.
- **V**: no exceptions, no RTTI, no heap allocation per frame; the tools must not disturb what they measure (the
  meter's cost per frame is itself measured and stated).
- **VI**: the meter's rule and the probe's search are pure logic, tested first; hardware-facing parts are verified
  by the example and on the 3DS.
- **VIII**: API pages, the guide and the example modes ship with the code; the docs never state a cost without its
  source (FR-16).
- **X**: a probe never runs in Release and never without being asked; it cannot be started over the network on a
  Release build.
- **XI**: all of it is optional and pays nothing when unused.
- **XII (stability)**: additions to `<nnh/profile.hpp>` and `<nnh/memory.hpp>` (stable headers) are **additive and
  born experimental**; `Stats3D` is in a header that is already experimental. The `.nnhs` command and the typed
  `nnh` command are additive, and they are **stable from the release that ships them**: the stability page has
  an experimental class for parts of headers only, so their spelling is final for 1.x unless the page changes
  (open question Q12).
  FR-13 changes what `region_stats(Vram)` returns on the console (from 0 to the true number): a fix of an
  undocumented value, to be listed in the changelog. Log and build output text stay outside the promise.

## Open questions

- [x] **Q1 What the console can measure.** Does the graphics library's own frame timing give a usable GPU time, or
  must the engine take its own timestamps around the wait? If neither is reliable, FR-8's GPU part is dropped and
  the probe is the only instrument. Needs a console spike before the plan.
  **Decided (2026-12-07, delegated by the maintainer):** both, with a measured fallback. The engine always takes its
  own timestamps around the platform's wait (so "the wait" is measured on every system), and the platform may also
  report the GPU's busy time of the previous frame through a new contract query that can answer "unknown". The 3DS
  answers with citro3d's own drawing time (the cheap variant: no change to how the frame waits); the PC and the fake
  platform's default answer "unknown". From the two, pure core arithmetic splits the wait into "waiting for the GPU"
  and "idle until the refresh". The console spike (`examples/models/tests/parts.nnhs`, 2026-12-09) found citro3d's time usable (GPU 7.68 ms for the fill case, 1.52 ms for the draws case); if
  citro3d's time proves unusable, the 3DS answers "unknown" (one line) and the wait stays one part. Why: the code
  works either way and nothing waits on the spike.
- [x] **Q2 The verdict's rule.** Proposed: pass = no slot lost on the clock and no stall in the window; late frames
  are reported, not judged. The first game ended with a stricter rule (also no measured frame above 25 ms). Which
  one is the engine's, and what is a stall (how many slots)?
  **Decided (2026-12-07, delegated by the maintainer):** each frame's interval, between two points right after the
  platform's wait for the display, is rounded to whole display slots; slots lost = slots − 1. Pass = at least one
  frame measured and no slot lost. A **stall** is a frame of 3 slots or more (50 ms; its lost slots count too, it is
  named apart so a load hiccup is visible); a **late** frame rounds to one slot but is more than 2 % over it, and is
  reported, not judged. Why: the rounding makes "a frame over 1.5 slots (25 ms) missed its slot", today's rule and the
  first game's stricter one, the same thing, so AC-2's PASS and FAIL do not move, while a long frame now counts every
  slot it lost.
- [x] **Q3 The probe in the engine, or as a documented method?** Recommendation: in the engine; it is the only way
  to see CPU and GPU together, and every game on the console needs it.
  **Decided (2026-12-07, delegated by the maintainer):** in the engine, as recommended. Why: the busy load must sit
  at one point of every frame, the held frame's paused ticks included, which only core reaches.
- [x] **Q4 Hooking `operator new`.** The engine replaces it in Debug and Development (a game that also replaces it
  must then win the link), or the game opts in by including one engine-provided source or macro in its program?
  Recommendation: opt-in, so nothing changes for games that do not ask. Either way it must live with the engine's
  own test framework, which already replaces the global `operator new` in `nnh_tests` (`tests/framework/`, the
  counter behind every "allocation counter reads 0" criterion).
  **Decided (2026-12-07, delegated by the maintainer):** opt-in, as recommended: `nnh_add_game(... COUNT_NEW)` links
  one engine source that replaces the global `operator new` and `delete` in Debug and Development (nothing in
  Release). A game with its own `operator new` does not use the keyword and calls the public `note_new()` from its
  own replacement instead; `nnh_tests`' counter calls the same function, so the engine's query is tested there.
  Without either, the query reads 0 and says it is not counting. Why: nothing changes for a game that does not ask,
  and no two replacements ever meet in one link.
- [x] **Q5 VRAM.** Count the engine's targets in `region_stats(Vram)` (FR-13), or only document that they are
  outside it?
  **Decided (2026-12-07, delegated by the maintainer):** count them. A contract query gives the bytes a platform
  holds in a region outside `nnh::mem` (the 3DS: its render targets, from the sizes and formats it creates them
  with); core adds them to the region's stats under the engine tag `targets`. The simulator reports the 3DS's numbers
  for the same targets (D4: overruns show on PC first). Why: FR-13 asks for the VRAM in use, and the number is cheap
  and exact.
- [x] **Q6 The overlay page (FR-11)** now, or as a later step of the same roadmap line?
  **Decided (2026-12-07, delegated by the maintainer):** now, in part A: a **Frame** page after Stats in the overlay's
  SELECT + R cycle. Why: it reads only numbers part A computes anyway, and it is the console's only display of them.
- [x] **Q7 Engine scope names**: documented but not stable (recommended), or part of the 1.x promise?
  **Decided (2026-12-07, delegated by the maintainer):** documented, not stable, as recommended. Why: the engine's
  inner steps will move; the profile page lists them with that warning.
- [x] **Q8 Model numbers**: always one line per model in the build output, a report file in the build folder, an
  `nnh` command (`nnh assets <game>`), or more than one of these?
  **Decided (2026-12-07, delegated by the maintainer):** a report file per model in the build folder, beside the
  conversion's dependency file (never packed into the game), with one line of numbers; an `nnh assets` command is
  left for later. Why: the smallest that satisfies FR-14; a line per model on every build would bury warnings.
- [x] **Q9 One spec or two.** The tooling (FR-1 – FR-14) and the measured "Costs" (FR-15, FR-16) need different
  work: code, and a long console session. Split the docs half into its own lean spec?
  **Decided (2026-12-07, delegated by the maintainer):** one spec in two parts: **part A** the tooling (FR-1 – FR-14,
  FR-17), **part B** the console session that fills "Costs" (FR-15, FR-16) with part A's probe. Why: part B is only a
  measurement and its docs; a separate spec would repeat this one's context.
- [x] **Q10 The simulator's verdict.** "Measured only" by default (FR-2), or strict when the PC keeps up and
  measured only when it does not? And the build flavour: today `examples/platformer` judges Development builds
  (also on the PC) and prints "not judged (Debug)" in Debug builds, on the console too. Does the engine's meter
  keep "Debug is not judged", or judge every flavour on the console?
  **Decided (2026-12-07, delegated by the maintainer):** "measured only" in the simulator by default, however fast
  the PC is, and in a Debug build on the console too; the console judges Development and Release builds; a strict
  meter or probe judges anyway. A measured-only window passes and its line says so (`60 Hz PASS (measured only)`), so
  one script serves the PC and the console. Why: the simulator's speed says nothing about the console, and neither
  does a Debug build's.
- [x] **Q11 The meter in Release.** FR-17 makes every call compile in Release and do nothing. The meter (FR-1)
  only reads frame times: should it still measure in Release (a game could show "60 Hz held" to a player), or
  be empty there like the rest?
  **Decided (2026-12-07, delegated by the maintainer):** the meter's arithmetic (frame times given to it, its counts,
  verdict and line) works in every build and is linked only when called; what reads the engine's own measurements
  (the meter's per-frame update, the frame's parts, the probe, the busy load, the `new` count) is empty in Release,
  where the engine takes no extra timestamps. Why: the arithmetic is pure and costs nothing unless used (the
  platformer's tested trials use it in every build), while Release stays free of the engine's instruments (AC-12).
- [x] **Q12 The class of the script and `nnh` commands.** Stable from their first release, as the stability page
  has it today, or experimental with a new class on that page? Shared with spec 035's Q12 and specs 041 and 042.
  **Decided (2026-12-07, delegated by the maintainer):** stable from the release that ships them, as the page has it
  today and as specs 039 and 041 decided for their script lines. Why: a script line is cheap to spell once, and a new
  stability class is a bigger change than this spec.

## For the maintainer

Decisions taken for you that you may want to look at again:

1. **The verdict rounds each frame to whole slots** (Q2): a frame over 1.5 slots lost a slot, as today; a stall is
   3 slots or more; late frames are reported, never judged.
2. **The simulator and Debug builds are "measured only"** (Q10) unless a meter or probe is strict, and a measured-only
   window prints `PASS (measured only)`: `pc-dev` no longer judges the platformer's benches.
3. **Counting `new` is opt-in** (Q4) with `COUNT_NEW` in `nnh_add_game()`, or `note_new()` from a game's own
   `operator new`.
4. **VRAM now includes the engine's render targets** (Q5), under the tag `targets`: on the console `region_stats(Vram)`
   stops reading 0 (a changelog line).
5. **The GPU part is citro3d's own drawing time** (Q1) until the console spike says otherwise; without it the wait is
   one part.
6. **The meter's arithmetic works in Release** (Q11), the engine's instruments do not.
7. **Part B, the "Costs" numbers, is a console session** (Q9) after part A's console run. Part A's console run
   passed (2026-12-08 and 2026-12-09: the platformer's `level`, `doors`, `gate`; `probe`, `parts`, `vram`; the
   foundation's `news`), so part B is next.
