# curve — 3D curves you move along by distance

Header: `<nnh/curve.hpp>` · Spec: [042](../../specs/042-3d-motion-and-collision/spec.md) ·
Plan: [042](../../specs/042-3d-motion-and-collision/plan.md) · Decision: D72 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/rail`](../../examples/rail/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the exact results may change in
a minor release.

A `Curve3` passes through the game's control points (a rail, a patrol route, a camera path) and answers positions by
**distance** along it, in world units, not by "curve parameter": equal steps of distance cover equal lengths of curve.
A `CurveCursor` is a small value that moves along a curve at a speed in units per second, one frame at a time, with an
optional speed profile. Pure logic: no drawing, no events, no allocation after creation, the same bits on the PC and
the 3DS. It needs only [`<nnh/math3d.hpp>`](math3d.md); a 2D route is a curve with z = 0.

Not [spec 025's `PathFollower`](pathfinding.md#the-follower): that one tells a 2D mover which waypoint of a found
path to head for and leaves the movement to the game; a `CurveCursor` owns a distance along a curve.

```cpp
#include <nnh/curve.hpp>

const nnh::Vec3 points[] = {{0, 0, 0}, {0, 0, -100}, {1, 0.5f, -101}, {1, 0.5f, -201}, {30, 10, -300}};
nnh::Result<nnh::Curve3> made = nnh::Curve3::create({.points = points, .count = 5});
if (!made) { NNH_LOG_ERROR(game, "%s", made.error().message); return; }   // "curve: point 3 repeats point 2"
rail_ = std::move(made.value());

static constexpr nnh::SpeedStretch kFlight[] = {{0, 20, 0}, {100, 5, 10}, {200, 30, 20}}; // from, speed, accel
ship_ = nnh::CurveCursor{20.0f};
ship_.set_profile({kFlight, 3});

// Each frame:
ship_.advance(rail_);
const nnh::CurveFrame f = ship_.frame(rail_);         // position, forward, up, right
model_.rotation = nnh::look_rotation(f.forward, f.up);
if (ship_.reached_end()) nnh::publish(StageCleared{}); // true on one frame only
```

## Making a curve

| Call | Result |
|------|--------|
| `Curve3::create(CurveDesc)` | one block, tag `curve`, or `InvalidArgument` naming the point |
| `Curve3::bytes_for(CurveDesc)` | the bytes `create_in` needs (0 for counts out of range) |
| `Curve3::create_in(CurveDesc, storage, bytes)` | the same curve in the game's storage (4-byte aligned, outliving the curve): allocates nothing at all, the same bits |

`CurveDesc`:

| Member | Default | Meaning |
|--------|---------|---------|
| `points`, `count` | — | the control points, 4 to 1,024 (`kMinCurvePoints`, `kMaxCurvePoints`), copied |
| `closed` | `false` | a loop: the last point joins the first |
| `up` | `{0, 1, 0}` | the reference up of the frame, any non-zero length |
| `samples_per_segment` | `32` | 8..64: the arc-length table's density (memory against accuracy, below) |

Refused with `InvalidArgument` and nothing made: fewer than 4 or more than 1,024 points ("a curve needs 4 points or
more, got 3"), no points, a NaN or infinite value ("curve: point 2 is not finite"), two consecutive points closer than
`kMinCurvePointGap` (10⁻³; "curve: point 3 repeats point 2"; a closed curve's last and first too: "point 0 repeats
point 7 (closed)"), samples outside 8..64, a zero or non-finite up, and points so far apart that the length
overflows. `Curve3` is move-only; destroying it frees its block (a `create_in` curve frees nothing).

**Memory:** 32 bytes + 12 per point + 4 per knot (segments + 2) + 4 per table sample (segments × samples + 1). With
32 samples that is about 144 bytes per segment: a 32-point open rail is 4.6 KB, the 1,024-point maximum 146 KB
(37 KB with 8 samples).

## The kind of curve

One kind: the **centripetal Catmull-Rom spline** (knots spaced by the square root of each chord, Yuksel, Schaefer and
Keyser 2011). It passes through every control point, and at any spacing of the points no segment has a cusp or loops
on itself. An open curve starts at the first point and ends at the last (its ends use mirrored phantom points); a
closed curve loops with a continuous tangent at the join. Segment `i` runs from point `i` to point `i + 1`.

## Queries

Distances: an open curve clamps them to `0..length()`, a closed curve wraps them; a NaN or infinite distance is 0.

| Query | Result |
|-------|--------|
| `length()` | the total arc length |
| `point(i)`, `point_count()`, `segment_count()` | the control points; segments = points − 1 open, = points closed |
| `point_distance(i)` | the distance of control point `i` (closed: `point_distance(point_count())` = `length()`) |
| `position_at(d)` | the point `d` along the curve |
| `tangent_at(d)` | the unit direction of travel there |
| `frame_at(d)` | `CurveFrame`: position, `forward`, `up`, `right` (below) |
| `position_at_param(t)`, `tangent_at_param(t)` | by raw parameter `t` in `0..segment_count()` (segment `floor(t)`, its fraction inside) |
| `distance_at_param(t)`, `param_at(d)` | between the two |
| `nearest(p)` | the distance of the curve's point nearest `p`: every sample is looked at (load time or rare queries) |
| `nearest(p, near, window)` | the same, looking only at the samples within `window` of `near` (per frame) |

Every query is `const` and stateless: any distance, in any order, gives the same bits.

### The frame

`frame_at` builds the basis with [`look_rotation`](math3d.md)'s rule: `forward` along the curve, `right` = the reference
up × backward (normalised), `up` = backward × right; so `look_rotation(f.forward, f.up)` turns a model along the curve,
and `right × up = −forward`. The three are unit and perpendicular and change smoothly along the curve. Where the curve
runs straight along the reference up, `look_rotation`'s fallback holds: travelling along +up, `up` is **+z**; along −up,
**−z**; never NaN (and with a reference up along z on a path along z, +y is used). There is no banking: a game rolls the
frame itself.

### Accuracy

Moving by equal distances covers equal lengths of curve within these bounds, measured on spec 042's test path (a 1.4-unit
segment between two 100-unit ones, the case where the first game's chord table was 5 % off; 1,000 equal steps, each
measured by 64 chords):

| `samples_per_segment` | worst step error |
|-----------------------|------------------|
| 8 | 0.36 % |
| 16 | 0.044 % |
| 32 (default) | 0.020 % |
| 64 | 0.018 % |

The total length matches a dense integration within 0.1 %. `nearest` finds points on the curve within 10⁻³ units or
10⁻⁵ of the length, whichever is larger. How: an arc-length table built at creation by Simpson's rule per sample; a
distance is found by a binary search in the table, a linear guess and exactly three Newton steps inside the sample.

### The same bits everywhere

Only IEEE + − × ÷ and correctly rounded square roots, in a fixed order, compiled without fused multiply-add. For
coordinates of magnitude 0 or within 2⁻²⁰…2²⁰ and consecutive points at least 10⁻³ apart (the documented range), no
intermediate value is subnormal, so the results are the same with and without flush-to-zero (proved by the tests, which
run every golden both ways) and on the 3DS.

## CurveCursor

A value of at most 32 bytes, trivially copyable: copy it to save a checkpoint.

| Member | Meaning |
|--------|---------|
| `CurveCursor(speed, end = CurveEnd::Stop)` | units per second; what happens at either end |
| `advance(curve)` | one 60 Hz frame: the speed moves towards its target, then the distance moves by speed / 60, then the end rule |
| `set_profile(SpeedProfile)` | stretches `{from, speed, accel}`, strictly ascending `from` (borrowed: keep the array alive); `{}` removes it |
| `set_distance(d)` | by hand (a checkpoint): keeps the speed |
| `set_speed(s)`, `set_end(e)` | the speed used without a stretch, the end rule |
| `distance()`, `speed()` | where and how fast |
| `stretch()` | the active stretch, −1 without a profile or before its first stretch |
| `forward()` | false while a `Bounce` runs back |
| `reached_end()` | true on exactly the frame an end was reached |
| `position(curve)`, `frame(curve)` | the curve's answers at `distance()` (the same bits as `position_at`/`frame_at`) |

**The profile:** at each frame the active stretch is the last one whose `from` is at or before the distance; its `speed`
is the target and the speed moves towards it by `accel / 60` per frame (`accel` 0: at once). Before the first stretch,
the cursor's own speed holds. A negative speed runs backwards. A profile out of order, with a non-finite number or a
negative `accel` asserts in Debug/Development and is ignored.

**The ends** (0 and `length()`, also on closed curves): `Stop` stays there (`reached_end()` once); `Loop` goes on from the
other end; `Bounce` turns back and flips `forward()`.

**Other rates:** call `advance()` on the frames a [`StepClock`](step-clock.md) steps (3/10 slow motion: 30 calls in 100
frames lands where 30 calls in a row do).

**Cost:** the cursor keeps the table sample of its last advance, so the next lookup walks a few entries instead of a
binary search; the answers are the same bits.

## Costs

On an Old 3DS 64 position-and-frame queries take 1.95 ms a frame (worst 2.08 ms; `examples/rail` bench, Old 3DS XL, Development build, 2026-12-08, line
`curve 64 queries`), about 30 µs a query; a rail game asks a few a frame. Budget 2.5 ms, accepted by the maintainer
on 2026-12-09 over the spec's 0.2 ms target (spec 042 AC-11). Fewer table samples (S = 16) were considered and
rejected: the cost is the three Newton steps and the frame, not the table search.

What a query by distance does: a search of the table (a binary search, or a cursor's short walk), the segment's four
points read once, the speed at the sample's start, then three Newton steps of two speed evaluations each, then the
position (and, for a frame, the derivative). The Newton steps are most of the cost and do not depend on the table's
density: a smaller table saves memory and one step of the search, not time. A query per object per frame is the
expected use; when many objects share one distance, ask once and reuse the answer. Measured in the simulator
(`pc-dev`, 2026-12-08, `bench curve`): 0.060 ms for 64 frames, which is not the console's number.

## See also

[collision3d.md](collision3d.md) (rays and spheres), [tween.md](tween.md) (`Vec3` and `Quat` tweens),
[data.md](data.md) (`Vec3` fields for control points), the [models guide](../guides/models.md#moving-things-in-3d).
