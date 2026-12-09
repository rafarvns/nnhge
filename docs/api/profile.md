# profile — frame profiler and measuring a frame

Header: `<nnh/profile.hpp>` · Design: [architecture/debugging.md](../architecture/debugging.md), decisions D70 and D71
([decisions.md](../architecture/decisions.md)) · Spec: [038](../../specs/038-measuring-a-frame/spec.md)

```cpp
#include <nnh/profile.hpp>

void update_enemies() {
    NNH_PROFILE_SCOPE("enemies");   // times this scope
    ...
}
```

> Experimental in 1.x: spec 038's additions (the frame meter, the headroom probe, `busy`, the frame's parts, `scope`,
> the `operator new` count) may change in a minor release ([stability.md](stability.md)); the scopes and `slowest` are
> stable.

## Scopes

- `NNH_PROFILE_SCOPE(name)` times the enclosing scope; `name` must be a string literal (its address
  identifies the scope). Calls with the same name add up; nested scopes include their children.
- The debug overlay shows the slowest scopes of the previous frame. In code:
  `nnh::profile::slowest(out, max)` fills `ScopeStats{name, total, calls}`, slowest first.
- `nnh::profile::scope("gfx submit", out)` (experimental) reads one scope of the previous frame **by text**: scopes of
  the same name from different places add up; `false` when none ran (and always in Release).
- Up to 64 distinct scopes per frame; more are ignored. No allocation.
- Compiled out in Release (the macro expands to nothing).
- Timing uses the platform clock (3DS: ARM11 system tick, ~3.7 ns resolution).

### The engine's scopes

Documented, **not stable** (spec 038 Q7: the engine's inner steps will move). Builds: D = Debug, V = Development.

| Name | Covers | Builds |
|------|--------|--------|
| `gfx submit` | the 2D and 3D submission at the end of a frame | V |
| `gfx3d prepare` | the 3D pass's sorting and culling (inside `gfx submit`) | D, V |
| `stereo readout` | spec 041's stereo readout | D, V |
| `remote` | the console remote's per-frame poll | D, V |
| `audio mix` | the mixer's frame (spec 035) | D, V |
| `audio music` | streamed music's frame | D, V |
| `audio decode`, `audio read`, `audio seek` | inside `audio music`: one piece of a stream buffer decoded or converted (an Ogg track's per-frame share, D74, or a whole buffer), its file reads, a loop's seek | D, V |
| `transition` | a scene transition's frame | D, V |
| `tween update`, `camera`, `actions` | those modules' updates | D, V |
| `ui update`, `ui layout`, `ui draw` | a UI's frame | D, V |
| `live start`, `live page` | live values' application point and panel page (spec 030) | V |
| `live end` | live values' frame end | D, V |
| `loc switch` | a language switch | V |
| `load_font`, `load_sprite_library` | those loads | D, V |

## The frame meter (experimental)

```cpp
nnh::profile::FrameMeter meter;           // running from construction
void update() {
    meter.update();                       // once per frame: the engine's last frame interval
    if (done) {
        char line[nnh::profile::kMeterLineChars];
        meter.format(line, sizeof line, "level");
        NNH_LOG_INFO(game, "%s", line);   // "level: 600 frames, 0 slots lost, 2 late, 0 stalls, worst 17.4 ms,
    }                                     //  avg 16.7 ms: 60 Hz PASS"
}
```

- **The rule (D70).** A frame's interval runs between two *present points* (right after the platform's wait for the
  display). It is rounded to whole display slots (`kDisplaySlot`, 1/59.83 s, half up): **slots lost** = slots − 1, so a
  frame over 1.5 slots (25.07 ms) lost one. A **stall** is a frame of 3 slots or more (its lost slots count too); a
  **late** frame rounds to one slot but is more than 2 % over it: reported, never judged.
- **The verdict.** `verdict()`: `None` without frames; `Pass` without a lost slot; `Fail` with one; `MeasuredOnly` where
  60 Hz isn't judged: the simulator (its speed says nothing about the console's) and Debug builds. `MeasuredOnly`
  passes (`passed()`), and the line says `60 Hz PASS (measured only)`, so one script serves the PC and the console.
  `frames_judged()` tells which applies; `FrameMeter({.strict = true})` judges anyway.
- `add(Duration)` takes a given time in **any build** (a frame of 0 or less is not a frame); `update()` reads
  `last_frame_interval()`, which only Debug and Development measure (Release: 0, so `update()` counts nothing there).
- `start()` forgets and counts afresh, `stop()` keeps the counts, `reset()`, `skip(n)` leaves out the next `n` frames
  (a screenshot, a load, a log burst; counted in `counts().skipped`).
- `counts()`: frames, skipped, slots, slots_lost, late, stalls, worst, total, `average()`.
- `format()` writes at most `kMeterLineChars` (128) bytes, integers only: the PC and the console print the same text.
- A value the game owns (about 56 bytes), no allocation; linked only when called.

## Headroom (experimental)

The **headroom** of a frame is how much more it could do before it loses a display slot. The probe adds a calibrated
busy load right after each present point, searches on a grid for the largest load a window of frames still holds, and
confirms it. The difference between two probes is the cost of what changed between them, **CPU and GPU together**.

```cpp
nnh::profile::headroom_start({.window = 60, .grid = nnh::Duration::from_us(250)});
// ... about 12 s later the log says "headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 10 windows, 700 frames)"
const nnh::profile::HeadroomResult r = nnh::profile::headroom_result();
```

- `HeadroomDesc`: `window` frames per trial (10..600, 60), `settle` frames left out after a load change (0..120, 10),
  `grid` (50 µs .. 2 ms, 0.25 ms), `max` (one grid step .. one slot, 16 ms), `confirmations` (0..5, 2), `strict`.
  Out of range, already running, before `init()` or in Release: `headroom_start()` returns false (and logs why).
- The search: a baseline at no load (retried once; failing twice is `losing`, "the frame loses slots without load"), a
  binary search over the grid, then `confirmations` windows at the result; a failed confirmation steps down one grid step
  and confirms again. More than two step-downs, or a load that overshot its ask by more than a step (the clock is the
  limit), is **inconclusive**. With the defaults: about 10 windows of 70 frames, about 12 s.
- The load sits after the present point of **every display frame**, game frames and spec 030's paused ticks alike: a
  frame held by the pause is drawn again each tick, so its draw cost is real (FR-5). To measure one part of a real frame:
  pause, `set` a boolean live value that hides it, `step 1` (the held frame is then drawn without it), probe, `set` it
  back, `step 1`, probe again.
- `HeadroomResult`: state (Idle, Running, Done, Inconclusive, Cancelled), `headroom` (a multiple of `grid`), `losing`,
  `confirmations`, `windows`, `frames` (display frames, paused ticks included), `verdict` (`MeasuredOnly` in the
  simulator and in Debug builds unless strict). `headroom_cancel()` stops it.
- `format(out, size, result)` writes the log line (any build).
- From scripts and `nnh`: the `.nnhs` line `headroom [window N] [grid MS] [strict] [expect >= MS] [within N]` and the
  typed command `headroom [window N] [grid MS] [strict]`
  ([testing on the console](../guides/testing-on-the-console.md#headroom)).
- `busy(Duration)` spends about that much CPU now, by the clock (at most 100 ms, asserted): the probe's load, public for a
  game's own bench. Release: nothing.
- The probe holds about 200 bytes, static; nothing runs unless asked.

## Where the frame went (experimental)

`frame_parts()` returns the previous frame's parts (Debug/Development; Release: zeros):

| Part | From → to |
|------|-----------|
| `game` | the end of the probe's load → the next `nnh::frame()` call: update, draw, event dispatch |
| `load` | the probe's busy load |
| `submit` | `frame()`'s entry → after the platform's `end_frame()`: the 2D/3D submission, the debug pass |
| `engine` | → before the platform's wait: poll, input, the remote, the overlay (and spec 030's paused ticks' input) |
| `wait` | the platform's wait for the GPU and the display |
| `gpu_wait`, `idle` | the wait split by the GPU's time of the frame (`gpu`), when the system reports it |

They add up to `total()`, the frame interval. `can_measure_gpu()` says whether this system reports the GPU's time: the 3DS
does through citro3d's drawing time (usable: on an Old 3DS XL, 2026-12-09, `examples/models/tests/parts.nnhs` read a
GPU time of 7.68 ms for its `fill` case against 1.52 ms for its `draws` case, the fill-heavy frame's GPU share the
larger, as it should be); the
simulator doesn't model the console's GPU, so there `gpu_measured` is false, `gpu_wait` and `idle` read 0 and `wait`
is one part. In the simulator the display's pacing happens inside `end_frame()`, so the 60 Hz wait shows in `submit`.

The engine takes four clock reads a frame for this in Debug and Development (about 0.1 µs each on a PC; on an Old 3DS
XL 5.1 µs each, 20.41 µs a frame: `examples/models` `parts.nnhs`, line `probe: clock read`, 2026-12-09), none in Release.

## operator new (experimental)

- `new_calls_last_frame()`: global `operator new` calls between the last two present points; `new_calls()`: since the
  program started (a mark is a value read earlier); `counting_new()`: whether they are counted at all.
- Counting is **opt-in**: `nnh_add_game(... COUNT_NEW)` links an engine file that replaces the global
  `operator new`/`delete` (malloc and free) in Debug and Development. A game with its **own** `operator new` leaves
  `COUNT_NEW` out (two replacements would not link) and calls `nnh::profile::note_new()` from it.
- Without either, the queries read 0 and `counting_new()` is false. Release: nothing is hooked, the queries read 0.
- The overlay's Frame page shows the count ([debug.md](debug.md)).

## Release

Every call compiles in Release: the meter's arithmetic (`add`, `counts`, `verdict`, `passed`, `format`, `start`, `stop`,
`reset`, `skip`) and `frames_judged()` work there; everything that reads the engine's own measurements (`update()`,
`last_frame_interval()`, `frame_parts()`, `scope()`, the probe, `busy()`, the `new` count) is an empty inline or answers
zero, and the engine takes no extra timestamp. A game never wraps them in a build check.
