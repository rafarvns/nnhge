# smooth — moving a value towards a target so that it arrives

Header: `<nnh/smooth.hpp>` · Spec: [037](../../specs/037-deterministic-logic-kit/spec.md) ·
Plan: [037](../../specs/037-deterministic-logic-kit/plan.md) · Decision: D58 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/determinism`](../../examples/determinism/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the exact results may change in
a minor release.

`approach` moves a value towards a target by at most a step per frame; `smooth` moves it a fraction of what is left
per frame and then **snaps** to the target. Both land exactly on the target and answer it from then on. They exist for
`float`, `Vec2` and angles in radians; the `Vec3` forms are in [logic3d.md](logic3d.md). Pure functions: value in,
value out. No libm, no allocation. For inputs in the [documented range](#the-documented-range) no result is a
subnormal float, so the bits are the same on the PC and the 3DS. Rules for the whole game:
[determinism guide](../guides/determinism.md).

```cpp
#include <nnh/smooth.hpp>

camera_x = nnh::smooth(camera_x, player_x, 0.2f);       // a fifth of the way per frame; lands on player_x
speed = nnh::approach(speed, top_speed, 0.25f);         // +0.25 per frame, never past top_speed
heading = nnh::smooth_angle(heading, wanted, 0.15f);    // the short way round
```

## Functions

| Function | Result |
|----------|--------|
| `approach(float value, float target, float max_step)` | `target` when the distance left is at most `max_step`, else `value ± max_step`; never passes the target |
| `approach(Vec2 value, Vec2 target, float max_step)` | the same along the straight line to `target` (one square root) |
| `smooth(float value, float target, float factor, float snap = kSmoothSnap)` | the rule below |
| `smooth(Vec2 value, Vec2 target, float factor, float snap = kSmoothSnap)` | each coordinate smoothed on its own: each lands by itself |
| `angle_difference(float from, float to)` | the signed angle from `from` to `to` the short way round, in (−π, π] |
| `approach_angle(float angle, float target, float max_step)` | `angle` turned towards `target` by at most `max_step` the short way; result in (−π, π] |
| `smooth_angle(float angle, float target, float factor, float snap = kSmoothSnap)` | `angle` turned `factor` of the remaining way, landing like `smooth`; result in (−π, π] |
| `kSmoothSnap` | `1e-6f`, the default snap distance (far below a pixel) |

All are `constexpr` except `approach(Vec2, …)` (its square root).

## The rule of `smooth`

```
next = value + (target - value) * factor
answer target   when |target - next| <= snap   (the rest is small enough)
             or when next == value             (a step no longer changes the value)
answer next     otherwise
```

`factor` is the part of the remaining distance covered per frame, in (0, 1]. The second case matters
for large values: near 1,000,000 a float cannot add 0.01, so a plain smoother would stop short for ever; `smooth` lands
instead.

How long it takes: the distance left after n frames is `d · (1 − factor)ⁿ`, so the value lands on the first frame
where that is at most `snap` (rounding can move this by a frame for values very near the threshold). Worked number:
**0.65 → 0 with factor 0.2 lands after 60 frames** and answers exactly `0.0f` from then on.

The `Vec2` form works per coordinate, not by distance: a distance would need squares of tiny numbers, the very
underflow the helper exists to avoid. The two coordinates may land on different frames.

## Angles

Angles are radians, the engine's unit. `angle_difference` brings `to − from` into (−π, π] with one multiply, a cast
and a subtraction (no libm), so a turn from 3.0 to −3.0 goes on through π instead of back through 0. `approach_angle`
and `smooth_angle` take angles of any size and answer in (−π, π]; when they land they answer `target` brought into
that range.

## The trap these replace

The usual one-liner never arrives:

```cpp
x += (target - x) * 0.2f;      // walks towards target for ever
```

After the last input the distance shrinks by a fifth per frame, for ever. From 0.65 it passes the smallest normal
float (about 1.2·10⁻³⁸) after about 390 frames and goes on through **subnormal** floats. A PC keeps those; the 3DS
treats them as zero. The two systems then hold different bits, and a state checksum parts about six seconds after the
player lets go of the pad. No PC test could see it before the simulator copied the console's mode
([floats.md](floats.md)). The story and how to find such a line: [determinism guide](../guides/determinism.md#subnormals-and-the-simulators-mode).
The example shows both: `walk: raw …` and `walk: smooth …`
([subnormal_walk.cpp](../../examples/determinism/subnormal_walk.cpp)).

## The documented range

| Input | Range |
|-------|-------|
| values and targets | 0, or 2⁻³² ≤ \|x\| ≤ 2³² (about 2.3·10⁻¹⁰ to 4.3·10⁹) |
| `factor` | 2⁻¹⁶ ≤ factor ≤ 1 |
| `snap`, `max_step` | ≥ 2⁻³² |

Inside it **no helper returns or passes through a subnormal** (FR-6), so the results are the same bits whether or not
subnormals are flushed. The reason: a sum or difference of two floats that is not zero is at least one unit in the
last place of the smaller operand, and every product has both factors above 2⁻⁶³, far from the edge at 2⁻¹²⁶. A
property test checks it with the CPU's flags over 100,000 random inputs, and every test sequence is run with and
without the flush mode and compared bit for bit.

Outside the range the "same bits" promise is not made.

### Compiler options

These functions are inline: they are compiled in **your** source file, with your options. Do not build files that use
them with `-ffast-math`, or with fused multiply-add (`-march=native`, `-mfma`): a fused `value + (target - value) *
factor` rounds differently and the bits part from the console's. The engine's presets set none of them; the full list
and the CMake line for `-ffp-contract=off` are in the
[determinism guide](../guides/determinism.md#compiler-options-a-game-must-not-turn-on).

## Misuse / defined results

| Call | Result |
|------|--------|
| `approach` / `approach_angle` with `max_step` of 0 or less (or NaN) | the value unchanged |
| `approach(Vec2, …)` already at the target | `target` |
| `smooth` with `factor` 0 | `target` at once (no progress counts as landed); use `approach` or keep the value yourself to stand still |
| `angle_difference` beyond about 10⁹ turns apart, or not finite | 0 |
| `snap` larger than the distance | `target` at once |

Nothing here asserts or logs.

## Cost

A subtraction, a multiply, an addition and two comparisons per `smooth`. On the Old 3DS 1,000 `smooth` take 0.32 ms on
average (worst 0.40 ms; `examples/determinism` bench, Old 3DS XL, Development build, 2026-12-08, line `smooth1000`); budget 0.40 ms, accepted by the
maintainer on 2026-12-09 over the spec's 0.1 ms target.

## Example

[`examples/determinism`](../../examples/determinism/determinism_scene.cpp): the ship is smoothed towards the touched
point once per world step (`ship_.step(nnh::smooth(ship_.current, target_, 0.2f))`), and the cursor approaches its
target by 6 pixels per frame.
