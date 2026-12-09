# floats — tiny floats, the same on the PC as on the console

Header: `<nnh/floats.hpp>` · Spec: [037](../../specs/037-deterministic-logic-kit/spec.md) ·
Plan: [037](../../specs/037-deterministic-logic-kit/plan.md) · Decision: D59 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/determinism`](../../examples/determinism/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the behaviour may change in a
minor release.

A **subnormal** float is one too small to be stored in the normal form: below about 1.2·10⁻³⁸ (2⁻¹²⁶) for `float`.
The 3DS treats subnormals as zero, both as results and as operands; a PC keeps them unless told otherwise. So code
whose values get that small can give different bits on the two. The simulator tells the PC to do as the console does.
This header gives the same mode to code that runs without `nnh::init()` (a game's host unit tests) and says when a
frame met such a value. Rules for the whole game: [determinism guide](../guides/determinism.md).

```cpp
#include <nnh/floats.hpp>

void test_camera_settles() {
    const nnh::floats::FlushScope like_the_console;            // for this scope, on this thread
    (void)nnh::floats::take_subnormal();                       // forget what happened before
    for (int i = 0; i < 2000; ++i) camera.update(target);
    CHECK(!nnh::floats::take_subnormal());                     // nothing got too small on the way
}
```

## The simulator's mode

The simulator can treat subnormals as zero, in every PC preset (Debug, Development and Release): it turns the mode on
for the game's thread when the platform starts and puts the host's mode back at shutdown.

**The mode is on by default**, and the watch below warns in either mode. The engine's own test runner uses the same
default. `NNH_SIM_SUBNORMALS=keep` keeps the host's behaviour for one run. (The default waited while three engine unit
tests that feed subnormal inputs on purpose changed with it; the maintainer made flush the default on 2026-12-09, and
those tests now state the PC's facts under `FlushScope{false}`:
[plan 037, AC-8 report](../../specs/037-deterministic-logic-kit/plan.md#ac-8-report).) The default is one constant.

| Variable | Effect |
|----------|--------|
| `NNH_SIM_SUBNORMALS=flush` | this run treats subnormals as zero, as the 3DS does (the default) |
| `NNH_SIM_SUBNORMALS=keep` | this run keeps the host's own behaviour: subnormals stay |
| `NNH_SIM_SUBNORMAL_WARN=all` | Debug/Development: warn about every frame that met a subnormal |
| `NNH_SIM_SUBNORMAL_WARN=off` | Debug/Development: never warn, and count nothing |

Without `NNH_SIM_SUBNORMAL_WARN` the first such frame is warned about and every one is counted. See also
[simulator.md](simulator.md).

The mode is **per thread**. The simulator's audio thread keeps the host's mode (the mixer's output is in no checksum).
A thread the game starts itself on the PC starts with the host's mode: give it a `FlushScope`.

## Queries and the scope

| Name | What |
|------|------|
| `flush_supported()` | true when this system can treat subnormals as zero: the 3DS (always does) and x86 PCs; false on other hosts for now |
| `flushing()` | true when the calling thread treats subnormal results and operands as zero now |
| `FlushScope(bool flush = true)` | for its lifetime the calling thread flushes (or keeps subnormals, with `false`); the destructor puts back what was there |
| `subnormal_stats()` | the frames whose arithmetic met a subnormal (below) |
| `take_subnormal()` | "did this thread's arithmetic meet a subnormal since the last call?" |

`FlushScope` works **without `nnh::init()`**: it only changes the calling thread's floating-point control word. Scopes
nest; each restores what it found, so `FlushScope keep{false}` inside a flushing scope keeps subnormals until it ends.
A scope is not copyable. On the 3DS, and on hosts that cannot flush, it changes nothing; the same code compiles for
every system.

The engine's own test runner follows the same variable and the same default, and says which in its summary line
(`(subnormals kept)`). A game's own test program does neither: put a `FlushScope` at the top of `main()` or in each
test.

## The watch

In Debug and Development the simulator reads the CPU's sticky flags once per frame.

```cpp
struct SubnormalStats {
    std::uint32_t frames = 0;        // how many game frames met a subnormal since nnh::init()
    std::uint64_t first_frame = 0;   // nnh::frame_count() of the first; 0 when none
    std::uint64_t last_frame = 0;    // and of the latest
};
SubnormalStats subnormal_stats();
```

- **When a frame is counted.** When the next `nnh::frame()` starts, the flags are read and belong to the frame that
  just ended. So during frame N's update the count covers frames up to N − 1. Frame 0 means "before the first frame"
  (code between `nnh::init()` and the first `nnh::frame()`); `first_frame` is also 0 when `frames` is 0.
- **What is counted.** The game's code: its update, its draw calls, its event handlers and its scene changes
  (`on_enter`, `on_exit`). **Not** counted: the engine's own drawing, the window system's work, and paused ticks
  (spec 030's pause: the overlay's arithmetic is not the game's).
- **The count restarts** at `nnh::init()`.

### The warning

One line on channel `app`, at warning level, for the first such frame of the run (or for every one, or none: the
policy above). While flushing, when a result was made zero:

```
frame 384: a float result was too small for the 3DS and became 0 (see docs/guides/determinism.md)
```

Otherwise (a subnormal operand was read, or the run keeps subnormals):

```
frame 384: a float was too small for the 3DS, which reads it as 0 (a subnormal; see docs/guides/determinism.md)
```

The line names the frame, not the code. To find the code, see
[the guide](../guides/determinism.md#finding-the-line-when-the-warning-fires).

### `take_subnormal()`

Answers whether the calling thread's arithmetic met a subnormal since the last call, and forgets it. It is for a host
test, around the code it suspects (the example at the top). Calling it does not hide anything from the frame's count.

| Mode | A result too small, made zero | A subnormal operand (a constant, a value from a file) |
|------|-------------------------------|--------------------------------------------------------|
| flushing | seen | **not** seen (it is read as zero, silently) |
| not flushing | seen (the result stays subnormal) | seen |

So a test that must catch subnormal **inputs** as well runs the code under `FlushScope keep{false}`.

The flags see libm too: `expf(-200.0f)` underflows by design and is reported like any other operation.

### Checking from a script

Declare a watch of the count and compare it with `expect-value`
([testing on the console](../guides/testing-on-the-console.md#live-values-in-scripts-spec-030)):

```cpp
std::int32_t subnormal_frames_ = 0;
nnh::live::Handle watch_ = nnh::live::watch("fp/subnormals", &subnormal_frames_);
// in update():
subnormal_frames_ = static_cast<std::int32_t>(nnh::floats::subnormal_stats().frames);
```

```
expect-value fp/subnormals == 0
```

## Where it works

| System | Mode | Watch |
|--------|------|-------|
| Simulator on x86 (x86-64, or 32-bit with SSE math), Debug/Development | on by default (`NNH_SIM_SUBNORMALS=keep` turns it off) | on, in either mode |
| Simulator on x86, Release | on by default (`NNH_SIM_SUBNORMALS=keep` turns it off) | off: `subnormal_stats()` answers `{}`, `take_subnormal()` false, nothing is watched or logged |
| Simulator on other hosts (ARM64…) | none for now: `flush_supported()` is false, `FlushScope` changes nothing | off; one log line at start (below) |
| 3DS | always flushing (libctru sets it for every thread); `flushing()` and `flush_supported()` are true | off for now (part B of the spec): `subnormal_stats()` answers `{}` and nothing is logged. `take_subnormal()` reads the console's status flags in Debug/Development (the probe saw them set on the Old 3DS, 2026-12-08) |

On a host that cannot flush, Debug and Development builds log once at `nnh::init()` (unless
`NNH_SIM_SUBNORMAL_WARN=off`):

```
this host cannot treat tiny floats as the 3DS does (they stay subnormal here): results near 1e-38 may differ on the console (see docs/guides/determinism.md)
```

## What the promise covers

What the 3DS (VFP11, flush-to-zero and default-NaN) does, what a PC with the mode on (SSE, flush-to-zero and
denormals-are-zero) does, and what the engine promises:

| Property | 3DS | PC with the mode | Promise |
|----------|-----|------------------|---------|
| A result below the smallest normal float | zero | zero | same bits |
| A subnormal operand (from a file, a constant) | read as zero | read as zero | same bits |
| The sign of a flushed result | always +0 (`00000000`, measured on the Old 3DS) | keeps the sign of the exact result (`80000000`) | **outside**: never branch on the sign of a zero |
| A result that rounds up to exactly 2⁻¹²⁶ | "too small" is judged before rounding: zero (measured on the Old 3DS) | judged after rounding: 2⁻¹²⁶ | **outside**: stay far from the edge |
| A NaN's bits | the default NaN `7FC00000`, payload dropped (measured on the Old 3DS) | sign and payload propagate; `0/0` is `FFC00000` | **outside for good**; [`Checksum`](checksum.md#what-add-folds) folds every NaN as one value |
| `double` | the same rules | the same rules (one control word) | same bits |

The two edge rows were measured on the Old 3DS by the example's probe (spec 037's console run, 2026-12-08) (`DETERMINISM_DEMO=probe`, or R in the example;
[fp_probe.cpp](../../examples/determinism/fp_probe.cpp)), which logs the bits of fixed operations for a script to
compare. The engine's helpers stay far from those values ([smooth.md](smooth.md#the-documented-range)); a game
should treat anything below 1e-30 as zero itself.

## Misuse / defined results

| Call | Result |
|------|--------|
| `FlushScope` on the 3DS or a host that cannot flush | changes nothing |
| `FlushScope` scopes ended out of order (kept alive past an outer one) | each restores what it found when built: keep them nested |
| `subnormal_stats()` / `take_subnormal()` in Release | `{}` / false |
| `subnormal_stats()` with `NNH_SIM_SUBNORMAL_WARN=off` | `{}`: nothing is counted |
| `take_subnormal()` before `nnh::init()` | works (host tests) |
| a "no subnormal" host test built as Release | proves nothing: `take_subnormal()` is always false there |

## Cost

The mode costs nothing per operation (subnormal arithmetic is, if anything, slower without it). The watch reads and
clears a control word once per frame and keeps a few words of static memory in core, Debug and Development only. A
Release game that never calls these functions gets no code from this header.
