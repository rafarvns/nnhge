# step_clock — game time in whole steps: slow motion, hit-stop, blended drawing

Header: `<nnh/step_clock.hpp>` · Spec: [037](../../specs/037-deterministic-logic-kit/spec.md) ·
Plan: [037](../../specs/037-deterministic-logic-kit/plan.md) · Decision: D58 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/determinism`](../../examples/determinism/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the behaviour may change in a
minor release.

A `StepClock` answers, once per frame, how many logic steps to run now, for a rate given as a whole fraction: 3/10 is
slow motion, 0 a frozen world, 2 double speed. `hold` gives hit-stop. The clock uses integers only, so for a rate and a
frame count the steps are the same on every system and slow motion replays exactly. `alpha()`, `blend` and
`Stepped<T>` draw smoothly between two steps. Rules for the whole game: [determinism guide](../guides/determinism.md).

```cpp
#include <nnh/step_clock.hpp>

nnh::StepClock world;                              // rate 1: one step per frame
nnh::Stepped<nnh::Vec2> ship;                      // the last two steps of the ship's position

void update() {
    if (slow_pressed) world.set_rate(3, 10);       // from the next advance()
    if (hit) world.hold(6);                        // hit-stop: six frames without a step
    for (int n = world.advance(); n > 0; --n) {
        step_world();                              // the game's logic
        ship.step(ship_position);
    }
}
void draw() { draw_ship(ship.at(world.alpha())); } // between the two steps
```

## `StepClock`

| Member | What |
|--------|------|
| `StepClock(numerator = 1, denominator = 1, max_steps = 4)` | rate `numerator / denominator` steps per frame; at most `max_steps` answered for one frame |
| `advance()` | call once per frame: how many logic steps to run now |
| `set_rate(numerator, denominator = 1)` | a new rate, seen by the next `advance()` |
| `hold(frames)` | hit-stop: the next `frames` answers are 0 |
| `alpha()` | the part of a step accumulated, in [0, 1) |
| `numerator()`, `denominator()`, `held()`, `max_steps()` | the rate, the frames of hold left, the cap |

16 bytes, trivially copyable: **a copy is a save**. Every member is `constexpr`.

### `advance()`

The clock keeps an integer accumulator. `advance()` adds the numerator to it, answers `accumulator / denominator`
(whole division) and keeps the remainder:

| Rate | Answers |
|------|---------|
| 1 (the default) | 1 every frame |
| 3/10 | 1 on frames 4, 7, 10, 14, 17, 20, …: 30 steps in every 100 frames; 0 on the others |
| 0 | 0 every frame: a frozen world |
| 2 | 2 every frame |
| 100, cap 4 | 4 every frame: steps above the cap are **dropped**, not kept for later |

The cap protects a frame from a rate set too high; it is not a catch-up mechanism.

### `set_rate`

The new rate is used by the next `advance()`: a rate set after frame 10's `advance()` shows in frame 11's answer. The
part of a step already accumulated is kept: the accumulator is rescaled to the new denominator
(`accumulator * new_denominator / old_denominator`, rounded down), so `alpha()` moves by less than one unit of the new
denominator and the picture does not jump. With a denominator of 1 the accumulated part becomes 0.

### `hold`

For the next `frames` calls `advance()` answers 0 and the accumulator stands (`alpha()` does not move); then the clock
goes on where it was, so every later step comes `frames` frames later. A hold during a hold keeps the longer of the
two: `hold(12)` with 5 frames left makes 12, `hold(3)` with 5 left changes nothing.

### Ranges

The numerator is 0..65535, the denominator 1..65535. A value outside asserts in Debug and Development and is clamped
into the range in every build (a denominator of 0 counts as 1). A `max_steps` below 1 counts as 1.

## Drawing between steps

At 3/10 the world moves on three frames in ten. Drawn as it is, that looks like a low frame rate. Keep the last two
steps of what you draw and blend them by `alpha()`:

```cpp
constexpr float blend(float previous, float current, float alpha);
constexpr Vec2  blend(Vec2 previous, Vec2 current, float alpha);
Color           blend(Color previous, Color current, float alpha);                        // include <nnh/gfx.hpp>
Transform2D     blend(const Transform2D& previous, const Transform2D& current, float alpha);  // <nnh/transform.hpp>
```

| Type | Rule |
|------|------|
| `float`, `Vec2` | `previous + (current - previous) * alpha`, per coordinate |
| `Color` | each channel blended, rounded to nearest and clamped to 0..255 (an `alpha` outside 0..1 never wraps a channel) |
| `Transform2D` | position and scale per coordinate; the rotation turned the **short way round** (`previous.rotation + angle_difference(previous.rotation, current.rotation) * alpha`), so the result may leave (−π, π]; `sin_cos` takes any angle |
| `Vec3`, `Quat`, `Transform3D` | in [logic3d.md](logic3d.md) |

`Stepped<T>` is the pair "previous and current":

| Member | What |
|--------|------|
| `previous`, `current` | the last two steps (public) |
| `set(value)` | both at once: a teleport or a spawn is not blended |
| `step(next)` | a new step: `current` becomes `previous`, `next` becomes `current` |
| `at(alpha)` | `blend(previous, current, alpha)` |

`at` finds `blend` for `T` by argument-dependent lookup, so `Stepped` works with the types above and with a game's own
type that has a `blend` in its namespace:

```cpp
namespace game {
struct Pose { nnh::Vec2 position; float lean; };
constexpr Pose blend(const Pose& a, const Pose& b, float alpha) {
    return {nnh::blend(a.position, b.position, alpha), nnh::blend(a.lean, b.lean, alpha)};
}
}
nnh::Stepped<game::Pose> pose;      // pose.at(world.alpha())
```

Two things to know:

- **At `alpha()` 0 the answer is `previous`.** Blended drawing shows the world up to one step behind the logic; that
  is what makes the motion even. At a whole rate (denominator 1) `alpha()` is always 0.
- **Blended values are for drawing only.** Keep them out of logic and out of checksums
  ([checksum.md](checksum.md#with-test-scripts)): the logic's state is `current`.

## Several clocks

Clocks are independent values. A world at 3/10, the player at full speed and a menu that no clock touches are three
loops in one `update()`:

```cpp
nnh::StepClock world{3, 10};
nnh::StepClock player;                       // rate 1

void update() {
    for (int n = world.advance(); n > 0; --n) step_enemies_and_bullets();
    for (int n = player.advance(); n > 0; --n) step_player();
    menu.update();                           // every frame, whatever the clocks say
}
```

### Driving the engine's frame-driven modules

Tweens, particles and sprite animators advance one frame per `update()` call. To put them in a clock's time, call
their `update()` once per step instead of once per frame:

```cpp
void step_world() {
    tweens_.update();          // a TweenSet: slow motion slows it, hit-stop stops it
    dust_.update();            // a ParticleEmitter
    hero_anim_.update();       // a SpriteAnimator
}
```

This needs objects the scene does **not** update for you: a `TweenSet` built without the scene (not `{*this, ...}`)
and an emitter that was not given `bind(scene)` (D30). A bound one is updated once per frame by its scene and would run
at full speed. See [tween.md](tween.md) and [particles.md](particles.md).

### Pause and step (spec 030)

A clock knows nothing about the engine's frames: it moves only when `advance()` is called. Under the debug pause the
game's `update()` does not run, so every clock stands; a stepped frame calls it once ([live.md](live.md)). No code is
needed for this.

## `time::FixedStep` is a different tool

[`time::FixedStep`](time.md#fixedstep) turns **measured** time into logic steps, so that logic keeps its speed when
frames are late. Its answers depend on the wall clock and are not replayable. A `StepClock` counts frames: it slows
down with the frame rate and replays exactly. Use a `StepClock` for anything a checksum or a replay must reproduce.

## Misuse / defined results

| Call | Result |
|------|--------|
| a denominator of 0 or below, or above 65535 | asserts (Debug/Development); counts as 1 / 65535 |
| a numerator below 0 or above 65535 | asserts (Debug/Development); counts as 0 / 65535 |
| `max_steps` below 1 | counts as 1 |
| `hold(0)` or a negative number | nothing |
| `advance()` twice in a frame | two frames of the clock's time |
| `blend` with `alpha` outside 0..1 | extrapolates (`float`, `Vec2`, transforms); `Color` channels clamp |

## Cost

16 bytes per clock, `2 × sizeof(T)` per `Stepped<T>`. `advance()` is an addition, a division and a comparison of
integers: 1,000 calls take 0.057 ms on an Old 3DS (worst 0.135 ms; `examples/determinism` bench, Old 3DS XL, Development build, 2026-12-08, line
`clock1000`; budget 0.08 ms). The kit's other costs: [random.md](random.md#cost), [smooth.md](smooth.md#cost),
[checksum.md](checksum.md#cost).

## Example

[`examples/determinism`](../../examples/determinism/determinism_scene.cpp): the world clock drives the stars, the
ship, the sparks and a `TweenSet`; L sets it to 3/10, B holds it for 12 frames. The cursor has a second clock that
stays at full speed. Everything in the world is drawn blended with `world_.alpha()`.
