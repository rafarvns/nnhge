# Determinism: the same result on the PC and the console

This page is about game logic that gives **the same result in the simulator and on the 3DS**, frame for frame: the
base of replays, of test scripts that compare a PC run with a console run, and of bugs that can be reproduced. The
engine's own modules already work this way and prove it with checksums. Spec 037 gives a game the same tools:

| Tool | Page |
|------|------|
| Seeded random numbers and a stateless hash | [random.md](../api/random.md) |
| Smoothing that lands on its target | [smooth.md](../api/smooth.md) |
| A checksum of the game's state | [checksum.md](../api/checksum.md) |
| Slow motion and hit-stop in whole steps, blended drawing | [step-clock.md](../api/step-clock.md) |
| The 3D forms of the above | [logic3d.md](../api/logic3d.md) |
| The simulator's float mode and the subnormal watch | [floats.md](../api/floats.md) |

All six headers are experimental in 1.x ([stability](../api/stability.md#experimental-in-1x)). The example
[`examples/determinism`](../../examples/determinism/main.cpp) uses every one of them.

## What "the same bits" covers

A `float` operation (`+ − × ÷`, a square root, a conversion to or from an integer) gives the same bits on a PC and on
the 3DS when both follow IEEE 754 with rounding to nearest, which both do. So logic made of those operations, **in the
same order**, with the same inputs, gives the same bits. Integers are never a problem.

Outside the promise:

| Thing | Why | What to do |
|-------|-----|------------|
| A NaN's bits | the 3DS answers one default NaN (`7FC00000`); a PC keeps signs and payloads (`0/0` is `FFC00000`) | never let logic depend on a NaN; [`Checksum`](../api/checksum.md#what-add-folds) folds every NaN as one value |
| The sign of a result that was too small and became zero | the Old 3DS answers +0 even for a negative result; a PC, with the simulator's flush mode too, keeps the sign (−0) | do not branch on the sign of a zero |
| A result that rounds up to exactly the smallest normal float (2⁻¹²⁶) | the Old 3DS judges "too small" before rounding (zero); a PC, with the flush mode too, after (2⁻¹²⁶) | stay away from the edge (next line) |
| Anything below about 1e-30 | near the subnormal edge | **treat it as zero yourself**: `if (speed < 1e-6f) speed = 0;` |
| libm (`sinf`, `expf`, `powf`…) | different libraries, different last bits | the engine's libm-free functions (below) |

The full table is in [floats.md](../api/floats.md#what-the-promise-covers).

## Subnormals and the simulator's mode

A float below about 1.2·10⁻³⁸ cannot be stored in the normal form; it becomes a **subnormal**. The 3DS treats
subnormals as zero. A PC keeps them.

The first game made with the engine found what that means. Its camera and ship used the usual smoother:

```cpp
x += (target - x) * 0.2f;
```

After the player let go of the pad, the distance shrank by a fifth per frame, for ever. In about 390 frames it fell
below the smallest normal float, and the PC went on, down through the subnormals to 2⁻¹⁴⁸. The console would have
stopped earlier: there the step itself becomes zero, and the value stays where it was (the example's walk ends on
bits `01874D98`, about 5·10⁻³⁸, with the mode on, and on `00000002` without it). From that frame on the two held different bits, and the checksum lines would have parted
about six seconds after the last input. **No PC test caught it**: every PC build agreed with every other. Only a code
review did.

Two things came of it:

1. **The simulator says when it happens, and can do as the console does.** In Debug and Development it warns, once
   per run, with the frame number, whenever a frame's game code produced or read a subnormal:
   `frame 384: a float was too small for the 3DS, which reads it as 0 (a subnormal; see docs/guides/determinism.md)`.
   With `NNH_SIM_SUBNORMALS=flush` the run also treats subnormals as zero, as the console does, so the bits are the
   console's (the warning then reads `... a float result was too small for the 3DS and became 0 ...`). The mode is
   asked for, for now ([simulator.md](../api/simulator.md#subnormal-floats), [floats.md](../api/floats.md)): **run
   your checksum scripts with it** before you trust them on the console.
2. **`nnh::smooth` and `nnh::approach` land.** They answer exactly the target after a bounded number of frames and
   never pass through a subnormal ([smooth.md](../api/smooth.md)): `x = nnh::smooth(x, target, 0.2f);`.

A value that became zero is not always a bug: with the mode on, the PC and the console agree on it. The warning says
"look here": a value that decays for ever is wasted work at best, and near the edge the two CPUs may still differ
(the table above). Make it land.

### Finding the line when the warning fires

The warning names a frame, not a line. To find the line, run the suspected logic in a host test and ask after each
part ([floats.md](../api/floats.md#take_subnormal)):

```cpp
#include <nnh/floats.hpp>

void test_no_subnormals() {
    const nnh::floats::FlushScope keep{false};     // not flushing: results and operands are both reported
    (void)nnh::floats::take_subnormal();           // forget what happened before
    for (int frame = 0; frame < 2000; ++frame) {
        update_camera();
        CHECK(!nnh::floats::take_subnormal());     // fails on the first frame the camera met one
        update_ship();
        CHECK(!nnh::floats::take_subnormal());
    }
}
```

`FlushScope` needs no `nnh::init()`. With `FlushScope{true}` the test runs as the console does, but a subnormal
*operand* (a constant, a value from a file) is then read as zero without a report; with `false` both are reported.
Build the test as Debug or Development: in Release `take_subnormal()` always answers false. In the simulator,
`NNH_SIM_SUBNORMAL_WARN=all` warns about every such frame, which shows whether it happens once or all the time.

## Compiler options a game must not turn on

| Option | What it breaks |
|--------|----------------|
| `-ffast-math`, `-Ofast`, `-funsafe-math-optimizations` | the compiler may reorder and simplify float expressions; the bits change with the compiler and its version |
| `-march=native`, `-mfma` | **fused multiply-add**: `a + b * c` is computed with one rounding instead of two, so the last bit differs from the console's |
| `-mfpmath=387` | x87's extended precision: intermediate results keep extra bits (32-bit x86 builds need `-msse2 -mfpmath=sse`) |

The engine's presets set none of them. Fusing can also happen without `-mfma`, on any target that has the instruction,
unless the compiler is told not to. The engine's own float code is built with `-ffp-contract=off`. **A game's files
with float logic should set it too**, as the example does
([`examples/determinism/CMakeLists.txt`](../../examples/determinism/CMakeLists.txt)):

```cmake
set_source_files_properties(world.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
```

This matters for the engine's inline helpers too: `nnh::smooth` is compiled inside your file, with your options.

## The order of operations

The same operations in another order give other bits (`(a + b) + c` is not `a + (b + c)`), and other random numbers.

- **Function arguments** are evaluated in an order the compiler chooses. `spawn(rng.next(), rng.next())` is not the
  same on every compiler. Draw into named variables, one statement each (or use braces, `{a(), b()}`, which are
  ordered) ([random.md](../api/random.md#draw-into-named-variables)). It does differ in practice: the PC's GCC (x86-64,
  any `-O`) evaluates `f(a(), b())` right to left and the 3DS's (devkitARM) left to right. The models example's comfort
  self-check printed another sum on the Old 3DS until its two draws for one call were named (spec 041's console run).
- **Iterate in a fixed order**: arrays, pools and the engine's `each` (slot order). Never sum or step things in the
  order of a hash map, of pointers, or of anything whose order depends on addresses.
- **Write float sums the same way everywhere.** A helper called from two places is the same order twice; two
  hand-written copies may not be.

## Compile-time floats

A compiler folds constant expressions itself, with IEEE rules, whatever mode the program runs in:

```cpp
constexpr float tiny = 1e-20f * 1e-20f;     // a subnormal constant, on the PC and on the 3DS alike
```

Arithmetic reads `tiny` as zero while flushing, so `x + tiny` is `x` on both systems. But a checksum of `tiny`'s
**bits** is not a checksum of zero. Do not write constants that small; write `0.0f`.

## libm

The C library's float functions are not part of the promise: `sinf`, `cosf`, `expf`, `powf` may differ in the last
bit between the PC's library and the console's. Some underflow by design: `expf(-200.0f)` gives a subnormal or zero,
and the subnormal watch reports it like any other operation. In logic, use the engine's functions, which are the same
bits everywhere: `sin_cos` ([transform.md](../api/transform.md)), the easings ([tween.md](../api/tween.md)), the 3D
math ([math3d.md](../api/math3d.md)), the angle helpers of [smooth.md](../api/smooth.md#angles). The square root is
correctly rounded on both systems and is safe. libm is fine for drawing-only values.

## Where random numbers come from

- From `nnh::Random` and `nnh::hash` ([random.md](../api/random.md)). **Never** from `rand()`, `std::random_device`,
  the standard distributions (their results differ between libraries) or a seed taken from the time.
- **One generator per purpose** (enemy patterns, drops, effects), so a new draw in one place does not shift the
  others. For "the value of thing N at time T", use `hash(seed, n, t)`: nothing to keep, nothing to shift.
- **Save `state` and `inc`** with the game's state, and put `state` in the checksum.
- A seed the player should not predict can come from the time **once**, at the start of a run; store it, log it, and
  everything after it is reproducible.
- The engine's own streams (particles, camera shake) are separate: drawing from yours never changes
  them, and the reverse.

## Checksums and scripts

Fold the logic's state into a [`Checksum`](../api/checksum.md) and log it every N frames:

```cpp
if (frame % 60 == 0) {
    nnh::Checksum sum;
    sum.add(frame).add(player).add(rng.state);
    for (const Enemy& e : enemies) sum.add(e);
    NNH_LOG_INFO(game, "frame %u sum %s", frame, nnh::hex8(sum.value()).text);
}
```

Then:

1. Write a `.nnhs` script that plays the game with fixed inputs
   ([testing on the console](testing-on-the-console.md)).
2. Run it in the simulator, with the console's float mode: `NNH_SIM_SUBNORMALS=flush nnh run <game> --pc --script
   tests/replay.nnhs`. Copy the sum lines from the log into
   `expect` lines: `expect "frame 60 sum 6056F862" 120`.
3. Run the same script on the console: `nnh run <game> --script tests/replay.nnhs`. The first line that differs names
   the 60 frames in which the two parted. Log more often to narrow it down.

**Count frames from something the script does**, not from the start of the program. A script's commands land on
exact frames relative to each other, but the frame the script attaches on differs by a frame or so from run to run
(and between the simulator and the console). The example starts a new run when A is pressed — it resets its state
and its frame counter — and the script's first command is `tap A`: every sum line then counts from that press
([`check.nnhs`](../../examples/determinism/tests/check.nnhs)).

Add a watch of `floats::subnormal_stats().frames` and an `expect-value fp/subnormals == 0` line to the same script
([floats.md](../api/floats.md#checking-from-a-script)).

Rules for the sum: members one by one, in a fixed order; logic state only. Integers fold by value, so `long`,
`std::size_t` and plain `char` (whose sizes or signs differ between the PC and the 3DS) give the same sum everywhere
([checksum.md](../api/checksum.md#what-add-folds)).

## Slow motion with step clocks

Do not multiply a delta time by 0.3: the float products differ from run to run with the measured time, and nothing
replays. Run the logic in **whole steps** and choose how many per frame with a
[`StepClock`](../api/step-clock.md): rate 3/10 runs three steps in ten frames, always on the same frames; `hold(12)`
is hit-stop. Tweens, particles and animators follow the clock when their `update()` is called once per step.

At 3/10 the world moves on three frames in ten; to keep the picture smooth, draw between the last two steps with
`Stepped<T>` and `clock.alpha()`. **Blended values are for drawing only**: they never feed back into logic and never
enter a checksum.

## What is never deterministic

| Thing | Use instead, in logic |
|-------|-----------------------|
| Wall-clock time: `time::delta()`, `time::Clock`, `time::FixedStep` ([time.md](../api/time.md)) | frame counts, `Frames`, a `StepClock` |
| The audio position (how far a sound or the music has played) | frame counts; start sounds from logic, never read logic from sound |
| The simulator's speed (fast-forward, a slow PC, a dragged window) and dropped frames on the console | nothing depends on it when logic counts frames |
| Threads: which one runs first | keep game logic on one thread; a thread of your own on the PC needs its own `FlushScope` |
| Uninitialised memory, padding bytes, pointer values | initialise everything; never checksum or hash an address |
| The system: language, clock, save files found | read once at the start, as inputs you can fix in a test |

## Checklist

- [ ] Logic counts frames or steps; no `time::delta()` in it.
- [ ] Random numbers only from `Random` / `hash`, seeded explicitly; draws in separate statements.
- [ ] Values that decay use `smooth` / `approach`, or are set to zero below a threshold of your own.
- [ ] No libm in logic; `sin_cos` and the engine's easings instead.
- [ ] Float logic files built with `-ffp-contract=off`; none of the forbidden options.
- [ ] Fixed iteration order; no sums in hash-map order.
- [ ] A state checksum logged every N frames; a script with `expect` lines copied from a PC run.
- [ ] The script passes with `--pc`, then on the console.
- [ ] No subnormal warning in the simulator's log (`expect-value fp/subnormals == 0`).
- [ ] Blended drawing values stay out of logic and out of the sum.
