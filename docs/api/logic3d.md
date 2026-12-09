# logic3d — the 3D forms of the game-logic kit

Header: `<nnh/logic3d.hpp>` · Spec: [037](../../specs/037-deterministic-logic-kit/spec.md) ·
Plan: [037](../../specs/037-deterministic-logic-kit/plan.md) · Decision: D58 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/determinism`](../../examples/determinism/main.cpp) (the 2D forms)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the exact results may change in
a minor release.

`approach`, `smooth` and `blend` for `Vec3`, `blend` for `Quat` and `Transform3D`, and the checksum feeds of `Vec3` and
`Quat`. They follow the rules of the 2D forms: [smooth.md](smooth.md), [step-clock.md](step-clock.md),
[checksum.md](checksum.md). Rules for the whole game: [determinism guide](../guides/determinism.md).

```cpp
#include <nnh/logic3d.hpp>
#include <nnh/step_clock.hpp>

camera_position = nnh::smooth(camera_position, wanted, 0.15f);   // lands on `wanted`, each coordinate by itself

nnh::Stepped<nnh::Transform3D> ship;                             // drawn between two logic steps
const nnh::Transform3D shown = ship.at(world.alpha());

sum.add(ship.current.position).add(ship.current.rotation);       // Vec3 and Quat in a checksum
```

## Why a separate header

This is the only header of the kit that includes `<nnh/math3d.hpp>` (it also includes `<nnh/checksum.hpp>` and
`<nnh/smooth.hpp>`). A 2D game that uses `<nnh/smooth.hpp>`, `<nnh/checksum.hpp>` or `<nnh/step_clock.hpp>` never gets
the 3D math through them; a compile test in the engine keeps it so. `Stepped<T>` and `Checksum::add` find the 3D
overloads by argument-dependent lookup once this header is included, so neither of the 2D headers knows them.

## Functions

| Function | Result |
|----------|--------|
| `approach(Vec3 value, Vec3 target, float max_step)` | `value` moved along the straight line by at most `max_step`; exactly `target` once within a step (one square root) |
| `smooth(Vec3 value, Vec3 target, float factor, float snap = kSmoothSnap)` | each coordinate smoothed on its own by [the rule of `smooth`](smooth.md#the-rule-of-smooth): each lands by itself; `constexpr` |
| `blend(Vec3 previous, Vec3 current, float alpha)` | `previous + (current - previous) * alpha`, per coordinate |
| `blend(Quat previous, Quat current, float alpha)` | `nnh::nlerp`: the short way round, normalised ([math3d.md](math3d.md)) |
| `blend(const Transform3D&, const Transform3D&, float alpha)` | position and scale as `Vec3`, the rotation as the `Quat` form |
| `nnh_checksum_feed(Checksum&, Vec3)` | folds `x`, `y`, `z` |
| `nnh_checksum_feed(Checksum&, Quat)` | folds `x`, `y`, `z`, `w` |

With the header included, `Stepped<Vec3>`, `Stepped<Quat>` and `Stepped<Transform3D>` work, and `Checksum::add` takes
a `Vec3` or a `Quat`. A `Transform3D` has no feed: add its `position`, `rotation` and `scale` (the order is yours to
fix).

- **`Quat` blend.** `nlerp` takes the shorter of the two arcs between the rotations and normalises the result. The
  same rule is planned for the `Quat` tween of spec 042, so a blended and a tweened rotation agree.
- **`q` and `−q`** are the same rotation but different bits: a checksum sees the difference. Keep a rotation's sign
  the way your logic made it.
- **Blended values are for drawing** and stay out of checksums, as in 2D.
- The range in which `smooth` and `approach` never meet a subnormal is the 2D one, per coordinate
  ([smooth.md](smooth.md#the-documented-range)). The non-inline functions are compiled in the engine with
  `-ffp-contract=off`.

## Misuse / defined results

| Call | Result |
|------|--------|
| `approach` with `max_step` of 0 or less (or NaN) | the value unchanged |
| `approach` already at the target | `target` |
| `blend` with `alpha` outside 0..1 | extrapolates (`Vec3`); for `Quat`, what `nlerp` gives there |
| `Checksum::add(Vec3)` without this header | compile error ("feed its members one by one") |

## Cost

A `Vec3` form costs three times its `float` form, plus one square root for `approach`; a `Quat` blend is one `nlerp`.
**Console checks pending**: the kit's targets on the Old 3DS ([smooth.md](smooth.md#cost)) are not measured yet.
