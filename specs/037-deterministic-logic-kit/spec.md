# Spec 037: Deterministic game-logic kit

Status: **implemented, console and Linux checks passed, budgets set** (part A, 2026-12-07: built, reviewed
([review](../../docs/reviews/2026-12-07-spec-037.md)) and checked on the PC and Linux; console: on the Old 3DS XL `probe.nnhs` passed (2026-12-09) and `check.nnhs` matched every sum and the self-check
`56A3FAFD` (2026-12-08) but failed its bench against the 0.1 ms targets; budgets set from that run (2026-12-09), the
re-run of `check.nnhs` with them passed with them on 2026-12-09; part B later, see
[tasks](tasks.md)). **The simulator's default is flush** (the maintainer's decision B0, 2026-12-09, after the
[plan's AC-8 report](plan.md#ac-8-report)). Approved 2026-12-07 (the maintainer approved specs 035–042
together and delegated the order and the open questions; the nine are decided below, each with its reason); [plan](plan.md) and [tasks](tasks.md) written the same
day (D58, D59; part A is built first, part B and the console checks are listed there)
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 002](../002-core-foundation/spec.md) (time, the platform contract, build flavors),
[spec 015](../015-tweens-and-timers/spec.md) (the frame clock and `Frames`). Works with
[spec 013](../013-console-remote/spec.md) (scripts that compare checksum lines on the PC and the console),
[spec 022](../022-scene-tree-and-transforms/spec.md) and [spec 026](../026-3d-foundation/spec.md) (values to blend)
without needing them.
Source: the game-gaps study, [S3](../../docs/plans/2026-12-07-game-gaps.md#s3-deterministic-game-logic-kit) (entries
G-39 – G-42; the first game's feedback entry FB-020). Optional for games (constitution XI).

## Problem and goal

NNHGE promises that what a game proves in the simulator holds on the console: the engine's own modules give the
same bits on the PC and the 3DS, and its examples prove it with checksums. A game that wants the same for its own
logic has to bring four small tools that the engine has inside but does not offer: seeded random numbers, smoothing
that ends, a checksum of its state and a way to slow time without floats. The first game on the engine wrote all
four (about 210 lines) and found the trap that matters most: its exponential smoothers walked down through
**subnormal** floats after the last input; the PC kept going down to 2⁻¹⁴⁸ while the console, which flushes
subnormals to zero, would have stopped earlier, so the checksum lines would have parted about six seconds after the
player let go of the pad. **No PC test could catch it**: both PC presets agreed with each other. Only a code review
did (FB-020, rated high by the game). After this spec a game has the four tools in public headers, a **simulator
that treats subnormals as the console does**, and one guide page on writing logic that gives the same result
everywhere.

## User stories

- As a game developer, I want a seeded random generator and a stateless hash that give the same numbers on the PC
  and the 3DS, so that enemy patterns, star fields and drops are reproducible in tests and replays.
- As a game developer, I want a smoothing helper that reaches its target and then stays there, so that my camera
  and ship stop exactly where they should on every system.
- As a game developer, I want to fold my game's state into one number and print it, so that a script can compare
  a PC run with a console run line by line.
- As a game developer, I want slow motion, hit-stop and a paused world with a moving menu without multiplying
  delta times by a float, so that slow motion replays exactly.
- As a game developer, I want the picture to stay smooth while the world runs at a third of its speed, so that slow
  motion does not look like a low frame rate.
- As a game developer, I want the simulator to behave like the console when a float underflows, and to tell me when
  that happened, so that a divergence shows up on my PC and not on the console a week later.
- As a game developer, I want one page that says what keeps my logic deterministic, so that I do not have to
  collect the rules from eight API pages.

## Functional requirements

### Seeded randomness

- **FR-1 A generator value.** A small plain value seeded with an integer gives a sequence of 32-bit numbers and,
  from them: an integer in a closed range without modulo bias, a float in [0, 1), a float in a range, a chance
  (true with probability p), a sign, an index to pick from N. It has no global state, is trivially copyable (a copy
  continues the same sequence, so a game can save and restore it), allocates nothing and uses no libm.
- **FR-2 A stateless hash.** A pure function of a seed and up to three integers gives a 32-bit number and a float
  in [0, 1): "the value for star 17 on frame 2400" without keeping a generator per star.
- **FR-3 The same bits everywhere.** For a seed, FR-1 and FR-2 give the same values on every host compiler and on
  the 3DS, at every optimisation level. Their golden values are part of the engine's tests.
- **FR-4 The engine's own streams are untouched.** Particles and camera shake keep their generators and their
  goldens; nothing a game draws from FR-1 changes what the engine draws, and the reverse.

### Smoothing that lands

- **FR-5 Approach and smooth.** `approach` moves a value towards a target by at most a step and lands exactly on
  it. `smooth` moves a value a fraction of the remaining distance per frame and **snaps to the target** once the
  remaining distance is below a documented threshold. Both exist for `float`, `Vec2` and `Vec3`, and for angles in
  radians, the engine's unit (the short way round). Pure functions: value in, value out. The `Vec3` forms, like
  every 3D form in this spec (FR-7, FR-11), are placed so that a game using only the `float` and `Vec2` forms
  does not get the 3D math header through them.
- **FR-6 No subnormals, a finite end.** For finite inputs inside a documented range, neither helper returns a
  subnormal value, and `smooth` reaches its target in a bounded number of frames and returns exactly the target
  from then on. The results are the same bits on the PC and the 3DS whether or not subnormals are flushed.

### A checksum of the state

- **FR-7 Folding values.** A checksum value takes integers, bools, floats (by their bits), `Vec2`, `Vec3`, `Quat`
  and byte ranges, in order, and gives a 32-bit result. Feeding a struct with padding is refused at compile time
  (members are fed one by one). `-0.0f` and `0.0f` are different inputs; the page says so. Every NaN is folded as
  the same value (added by Q2's answer: a NaN's bits differ between the PC and the console).
- **FR-8 Printing.** A helper formats the result as the eight upper-case hex digits the engine's examples print
  (`sum 6056F862`), so a `.nnhs` script's `expect` line can be copied from a PC run.

### Step clocks

- **FR-9 Time in whole steps.** A step clock has a **rate** given as a whole fraction (for example 3/10). Asked once
  per frame, it answers how many logic steps to run this frame (0, 1, or more when the rate is above 1, up to a
  cap), keeping the remainder in integers. Rate 1 is one step per frame; rate 0 is a frozen world. A rate change
  applies from the next frame. For a rate and a frame count the steps are the same on every system. A clock moves
  only when the game asks it: under spec 030's pause the game's update does not run, so the clock stands, and a
  stepped frame asks it once.
- **FR-10 Freezing.** A clock can be held for N frames (hit-stop) and resumes with its remainder kept.
- **FR-11 Drawing between steps.** The clock gives the fraction of a step already accumulated, and blend helpers
  give the value between a previous and a current step for `float`, `Vec2`, `Vec3`, `Quat`, `Color` and the
  transform values of specs 022 and 026. A `Quat` is blended the short way round and the result normalised, by
  the same rule as the `Quat` tween of [spec 042](../042-3d-motion-and-collision/spec.md) FR-12 (the engine has
  `nlerp` and `slerp`; the plan names the one both use). A small "previous and current" pair value keeps the two
  and takes a new step in one call. Blended values are for drawing: they are documented as outside the
  checksummed state.
- **FR-12 Several clocks.** Clocks are independent values: a world at 3/10, the player at 1, a menu unaffected.
  The engine's frame-driven modules (tweens, particles, animators) advance one frame per `update()` call; the page
  shows how to drive them from a clock by calling `update()` on step frames only.

### The simulator and subnormals

- **FR-13 Flush to zero in the simulator.** The PC platform can run the game with subnormal results and operands
  treated as zero, as the 3DS's floating-point unit does, for the game's update and draw and the engine's own
  frame work. It is on by default in every PC preset (Q1, decided below).
- **FR-14 The same mode in a game's host tests.** A game's unit tests that run logic without `nnh::init()` can
  turn the same mode on for a scope, so that "no subnormal on the way" tests mean on the host what they mean on
  the console. The same call compiles for every system; where subnormals are always flushed it changes nothing.
- **FR-15 Saying when it happened.** In Debug and Development the simulator can report that a frame's arithmetic
  produced or used a subnormal: a warning in the log with the frame number, once per run by default, and a query a
  test or a script line can check. In Release the query compiles and answers "none", and nothing is watched or
  logged (as spec 030's calls are empty there).
- **FR-16 Nothing else changes.** With the mode on, every engine example's self-check golden and every unit test
  gives the results it gives today. A difference found while building this is a finding to report before the
  default is chosen, not something to hide by changing a golden.

### The guide

- **FR-17 One page on determinism.** A guide gathers the rules now spread over the API pages: what "the same bits"
  covers, subnormals and FR-13, compiler options a game must not turn on, the order of operations, where random
  numbers come from, checksums and scripts, slow motion with step clocks, and what is never deterministic (audio
  position, wall-clock time, the simulator's speed). The API pages link to it instead of repeating it.

## Acceptance criteria

- **AC-1** (FR-1 – FR-3) Unit tests compare the first values of fixed seeds with golden numbers, for the generator
  and for the hash (one, two and three integers; its float in [0, 1)); range tests check the bounds are reached
  and never passed over 100,000 draws; a copied generator continues identically.
- **AC-2** (FR-4) The self-check goldens of `examples/particles` (`C5EF1A84`) and `examples/camera` are unchanged.
- **AC-3** (FR-5, FR-6) Tests: the game's reproduction (`x = 0.65`, 1,000 frames towards 0 with factor 0.2) ends
  with `x == 0` and `std::fpclassify(x) != FP_SUBNORMAL` at every frame; the same for `Vec2`, `Vec3` and an angle
  across the wrap; `approach` never passes its target. The sequences are bit for bit the same with FR-14's mode
  on and off.
- **AC-4** (FR-7, FR-8) Tests: a golden sum for a fixed list of values; the same values in another order give
  another sum; feeding a padded struct does not compile (a compile-fail check or a `static_assert` test); the
  printed form of `0x6056F862` is exactly `6056F862`, and of `0x0000001A` is `0000001A`.
- **AC-5** (FR-9 – FR-12) Tests: rate 3/10 over 100 frames runs exactly 30 steps in a fixed, documented pattern;
  rate 0 runs none and rate 2 runs 200; a 12-frame freeze delays every later step by 12 frames; the accumulated
  fraction is in [0, 1) and a blended value lies between its two steps. A rate changed during frame 10 first
  shows in frame 11's answer; a rate of 100 answers the cap, not 100. A compile check shows that the `float` and
  `Vec2` helpers, the generator, the checksum and the clock compile in a file that never includes the 3D math
  header (FR-5).
- **AC-6** (FR-13, FR-14) A platform conformance test: with the mode on, the product of two small normal floats
  that underflows is exactly 0 on the PC platform, as on the 3DS. A host test without `nnh::init()` turns the mode
  on for a scope and off again.
- **AC-7** (FR-15) A simulator run of a test program that deliberately walks into subnormals logs the warning with
  the frame number; the same program using `smooth` logs none. The same program builds in a Release preset, logs
  nothing there, and `scripts/check_release_strings.sh` finds none of the warning's text.
- **AC-8** (FR-16) The full `ctest` and every example's check script give the same results with the mode on and
  off, on Windows and on the Linux build VM; the list of any differences is in the plan's report.
- **AC-9** A new `examples/determinism`: a field of hashed stars, an object smoothed towards the touch point, slow
  motion by a button with a second clock that keeps the cursor at full speed, and a checksum line every 60 frames.
  `examples/determinism/tests/check.nnhs` gives the same lines in the simulator, on the Linux VM and on the
  console (`nnh: PASS`); a screenshot per `DETERMINISM_SHOT`.
- **AC-10** (console) On the Old 3DS XL: the example's sums equal the PC's; 1,000 random numbers cost under
  0.1 ms and 1,000 `smooth` calls under 0.1 ms (targets; budgets set from the run).
- **AC-11** (FR-17) `docs/guides/determinism.md` exists; `transform.md`, `camera.md`, `collision.md`, `tween.md`,
  `math3d.md` and `particles.md` link to it; `docs/api/simulator.md` documents the mode and how to switch it.

## Non-goals

- **Recording and playing back input** inside a game (attract mode, replays). Two games built it; it is large and
  touches input, and the study lists it as a candidate for a later spec, not this one.
- A fixed-point math library, or changing what the engine's float math returns.
- A time scale inside tweens, particles or animators: the step clock drives their `update()`.
- Springs, noise functions (Perlin, simplex), shuffles and weighted tables: candidates once a game needs them.
- Deterministic audio, or rollback and network play.
- Changing any engine module's random stream or any example's golden.

## Constraints

- **I**: the same API and the same results on the PC and the 3DS; no platform `#ifdef` in public headers. The
  flush-to-zero mode is platform work behind the contract; FR-14 reaches it through a public call.
- **II**: the evidence is from an Old 3DS XL: the first game's whole-stage replay (23,679 frames) gives the PC's
  checksum on the console only because every smoother was rewritten to land; the engine pages already note the
  console's flush in five places, each for its own module.
- **III**: the helpers are small and mostly header-only; no new include in existing public headers, and the 3D
  forms do not bring `<nnh/math3d.hpp>` or the transform headers to a game that uses only the others (FR-5).
- **V**: no exceptions, no RTTI, no heap allocation, no global mutable state in the helpers.
- **VI**: every helper is pure logic, tested first; the simulator mode is checked by a conformance test and by
  AC-8's before-and-after run.
- **VIII**: API pages for the new headers, the guide and the example ship with the code.
- **XI**: each tool stands alone; a game may use the checksum without the random numbers, or none of them.
- **XII (stability)**: the new headers are **born experimental**. Two things need care. Once the generator and the
  hash are declared stable, their sequences are frozen for 1.x (a game's replays depend on them), so the choice of
  algorithm is final at that point (open question Q4). And FR-13 **changes what existing arithmetic does in the
  simulator** if it is on by default: before `v1.0.0` that is free; after it, it is a behaviour change that needs
  an opt-in or a major version (open question Q1).

## Open questions

All nine were decided on 2026-12-07: the maintainer delegated them with the approval. Each answer is the spec's own
recommendation where it had one, else the smallest choice that satisfies the requirements. The design behind them is
in [plan.md](plan.md); the answers he may want to revisit are gathered under "For the maintainer" below.

- [x] **Q1 Is flush-to-zero on by default in the simulator, and when?** On by default before `v1.0.0` (with an
  opt-out for a release or two), on by default only in Debug and Development, or opt-in? Recommendation: on by
  default in every PC preset, decided before the 1.0 tag, after AC-8's measurement.
  **Decided (2026-12-07, delegated by the maintainer):** on by default in every PC preset (Debug, Development and
  Release) and in the engine's own test runner; `NNH_SIM_SUBNORMALS=keep` turns it off for a run. Why: a divergence
  that only a console shows is the bug this spec exists for, and before `v1.0.0` the change is free (XII). The
  measured fallback: AC-8 runs everything both ways first; if a golden or a test differs, the list goes into the
  plan's report and the default stays `keep` (one constant) until the maintainer has seen it.
  **Decided by the maintainer (2026-12-09): flush by default** (B0), the three tests changed to state the PC's facts
  under `nnh::floats::FlushScope{false}`.
- [x] **Q2 What exactly the 3DS does.** The docs say the console flushes subnormals; the plan must confirm the
  exact floating-point mode homebrew runs in (flush-to-zero, default NaN) and that every thread has it, and the
  simulator copies that and nothing more.
  **Decided (2026-12-07, delegated by the maintainer):** confirmed from the installed libctru (disassembly of
  `__system_initSyscalls` and `initThreadVars`): FPSCR = `0x03000000` on the main thread and on every thread libctru
  creates, which is flush-to-zero and default NaN on, round to nearest, no trapped exceptions. The simulator copies
  the flush (results and operands). It cannot copy default NaN on x86, so **the bits of a NaN are outside the
  promise** and the checksum folds every NaN as one value (FR-7 gained that sentence). Why: this is the hardware
  mode, read from the code that sets it. Three fine points need the console and are a pending check with its script
  (`examples/determinism/tests/probe.nnhs`): the sign of a flushed result, a result that rounds up to the smallest
  normal number (ARM decides "too small" before rounding, x86 after), and whether the status flags can be read
  there. The kit is correct either way: its helpers never get near those values (FR-6), and the guide lists them.
- [x] **Q3 Where the code lives.** New headers (`<nnh/random.hpp>`, `<nnh/checksum.hpp>`, a step-clock header) or
  additions to `<nnh/math.hpp>` and `<nnh/time.hpp>`, which are stable? Recommendation: new headers, so the stable
  ones are not marked "with experimental parts".
  **Decided (2026-12-07, delegated by the maintainer):** six new experimental headers, one per tool:
  `<nnh/random.hpp>`, `<nnh/checksum.hpp>`, `<nnh/smooth.hpp>`, `<nnh/step_clock.hpp>`, `<nnh/floats.hpp>` and
  `<nnh/logic3d.hpp>` (the `Vec3`, `Quat` and `Transform3D` forms of the others; the only one that includes the 3D
  math header). Why: the recommendation; each tool stands alone (XI) and no stable header changes.
- [x] **Q4 The generator.** Which algorithm (the engine already has an integer mix inside the core), and is its
  sequence promised for all of 1.x once stable?
  **Decided (2026-12-07, delegated by the maintainer):** PCG32 (XSH-RR 64/32, with a stream number) for the
  generator: 16 bytes, one 64-bit multiply per number, and published reference values the tests compare with. The
  stateless hash is built from the integer finalizer the core already uses (its constants copied into the public
  header; the core's private streams are not touched, FR-4). The sequences may still change while the headers are
  experimental; they are frozen for 1.x by the changelog entry that declares the header stable. Why: a known,
  tested generator beats one of our own, and a promise made while experimental could not be taken back.
- [x] **Q5 The checksum's algorithm**, and whether the engine's examples move to it. Moving changes their goldens
  once; not moving leaves several private copies.
  **Decided (2026-12-07, delegated by the maintainer):** FNV-1a 32 over each value's little-endian bytes, which is
  what every example's private sum already is, so a later move need not change a golden. The examples are not moved
  in this spec (a non-goal protects their goldens; moving them one by one, each golden shown unchanged, is part B).
  Why: it is the format the scripts and the docs already show, at four multiplies per 32-bit value on the console.
- [x] **Q6 The subnormal warning (FR-15)**: on by default in Debug and Development, or asked for by an environment
  variable? And is a script command (`fail-on-subnormal`) wanted? A `.nnhs` command is part of the stable script
  language from the release that ships it (the stability page has no experimental class for commands; see spec
  035's Q12), so its spelling would be final for 1.x.
  **Decided (2026-12-07, delegated by the maintainer):** the warning is on by default in Debug and Development,
  once per run; `NNH_SIM_SUBNORMAL_WARN=all` warns on every such frame and `=off` never. **No new script command:**
  a script checks the count with the commands it has (`expect-value` on a watch the game declares from the query,
  or `expect` on a line the game logs). Why: a warning nobody had to ask for is what catches the bug; a script
  command would be frozen for 1.x before one game has used it.
- [x] **Q7 The snap threshold of `smooth`**: absolute (the first game used 1e-6), relative to the values, or a
  parameter with a default?
  **Decided (2026-12-07, delegated by the maintainer):** a parameter with the absolute default 1e-6 (the value the
  first game's 23,679-frame replay ran with), plus one rule that makes large values land too: when a step no longer
  changes the value (the remaining distance is below what a float can add at that size), the result is the target.
  Why: an absolute threshold alone never lands near 1,000, where a float's step is 6e-5.
- [x] **Q8 Hosts other than x86-64.** Is the mode required on ARM64 hosts (a Mac, Windows on ARM) for 1.0, or best
  effort with a doctor warning?
  **Decided (2026-12-07, delegated by the maintainer):** required on x86 hosts (64-bit, and 32-bit built with SSE
  math as the Linux check builds it); on any other host the simulator runs without the mode, says so once in the
  log of Debug and Development builds, and `floats::flush_supported()` answers false. ARM64 hosts and the
  `nnh doctor` line are part B. Why: the project has no ARM64 host to test on, and untested float-mode code is
  worse than a clear "not on this host".
- [x] **Q9 `time::FixedStep`.** It is driven by the wall clock and is not deterministic. Should its page point to
  the step clock, or should it gain a frame-driven mode instead of a new type?
  **Decided (2026-12-07, delegated by the maintainer):** `FixedStep` stays as it is (stable, wall clock); its page
  and header comment point to the step clock for anything that must replay. Why: a second mode would change a
  stable type's meaning, and the two answer different questions.

## For the maintainer

Decisions taken for you that you may want to look at again (each is cheap to change while the headers are
experimental):

1. **The simulator was to flush subnormals by default, in Release too** (Q1). AC-8's measurement found three engine
   unit tests whose results change with the mode on (they feed subnormal values on purpose; no example golden
   moves), so by Q1's own rule the default stayed `keep` ([plan's AC-8 report](plan.md#ac-8-report)).
   **Decided by the maintainer (2026-12-09): flush by default** (B0): `kFlushByDefault = true` for the simulator and
   the test runner, the three tests under `nnh::floats::FlushScope{false}`, the conformance test
   `simulator_default_flushes`; `NNH_SIM_SUBNORMALS=keep` keeps subnormals for a run.
2. **No `.nnhs` command for subnormals** (Q6): scripts use `expect-value` on a watch. Say so if you want
   `fail-on-subnormal` after all; its spelling is then final for 1.x.
3. **PCG32** as the generator and **FNV-1a 32** as the checksum (Q4, Q5).
4. **The checksum folds every NaN as one value** (Q2): an addition to FR-7, because the console's default-NaN
   mode cannot be copied on a PC.
5. **`smooth` for `Vec2` and `Vec3` works per coordinate** ([plan](plan.md#smoothing)): each coordinate lands on
   its own, with no square root and no tiny squares. `approach` moves along the straight line by at most the step
   (one square root, exact on every system).
6. **ARM64 hosts (Apple silicon) get no flush mode yet** (Q8), only a log line; part B.
7. **Six new headers** instead of additions to `math.hpp` and `time.hpp` (Q3); `time::FixedStep` unchanged (Q9).
8. **On the console:** `probe.nnhs` passed (2026-12-09; a flushed result is +0, a result rounding up to 2⁻¹²⁶ is 0,
   NaNs are `7FC00000`, the status flags are seen). `check.nnhs` (2026-12-08) matched every sum and the self-check, and
   its bench missed the 0.1 ms targets: 1,000 calls of `random` 0.095 ms, `smooth` 0.32 ms, `checksum` 0.40 ms,
   `StepClock` 0.057 ms. **Decided by the maintainer (2026-12-09): budgets 0.12 / 0.40 / 0.50 / 0.08 ms**
   (`examples/determinism/bench.cpp`). Pending: `check.nnhs` again with the budgets.
9. **Added while building** (each in the plan's "Refinements"): `Random::range` takes `int` (on the 3DS
   `std::int32_t` is `long`, which made `range(1, 6)` ambiguous); the 3DS reads its status flags for
   `take_subnormal()` already, unverified until the probe runs; the watch counts the game's code only (the engine's
   drawing and paused ticks are left out); the example counts its frames from a button press, because a script does
   not attach on the same frame every run.
