# collision3d — tests between 3D shapes

Header: `<nnh/collision3d.hpp>` · Spec: [042](../../specs/042-3d-motion-and-collision/spec.md) ·
Plan: [042](../../specs/042-3d-motion-and-collision/plan.md) · Decision: D72 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/rail`](../../examples/rail/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the exact results may change in
a minor release.

Spheres, axis-aligned boxes and planes, and the tests a 3D game asks every frame: do two shapes overlap, where does a
ray hit, did a shot that moved this frame pass through a target (it never tunnels, however fast), which of the game's
spheres does a ray or a moving sphere hit first. Plain values and functions in spec 019's namespace `nnh::collision`,
with **the same layer bits and the same `detects` rule** as the 2D queries ([collision.md](collision.md#layers-and-masks)),
so one layer enum serves 2D and 3D. No drawing needed (3D can be off), no allocation, no state; the same bits on the PC
and the 3DS. Physics (bodies, response) is not here.

```cpp
#include <nnh/collision3d.hpp>
namespace col = nnh::collision;

struct Drone { nnh::Sphere body; GameLayers layers; int hp; };

// A shot that moved from `before` to `after` this frame, against every enemy drone:
col::Hit3 hit;
if (col::segment_cast(before, after, col::sphere_view(drones, count, &Drone::body, &Drone::layers), hit,
                      {.mask = kEnemy}))
    drones[hit.index].hp -= 1;   // hit.fraction: how far along the move; hit.point, hit.normal

// The drone under a touch, from the ray the camera gives:
const nnh::Ray3 ray = nnh::gfx3d::screen_ray(camera, {touch.x + 0.0f, touch.y + 0.0f});
if (col::raycast(ray, 500.0f, col::sphere_view(drones, count, &Drone::body), hit)) select(hit.index);
```

## Shapes

| Type | Members | Notes |
|------|---------|-------|
| `nnh::Sphere` | `center`, `radius` | closed: its surface belongs to it. Also a mesh's `bounding_sphere()` |
| `nnh::Aabb3` | `min`, `max` | closed: its faces belong to it. Also a mesh's `bounds()` |
| `nnh::Plane` | `normal` (unit, not normalised here), `offset` | the points p with `dot(normal, p) == offset` |
| `nnh::Ray3` | `origin`, `direction` | from [`<nnh/math3d.hpp>`](math3d.md); distances are in units of the direction's length |

`Sphere` and `Aabb3` moved here from `<nnh/mesh.hpp>` (which includes this header, so code using them compiles
unchanged).

## Overlaps

`contains(sphere, point)`, `contains(box, point)`, `overlaps(sphere, sphere)`, `overlaps(sphere, box)`,
`overlaps(box, box)`: yes or no. Squared distances are compared (no square root decides), so **touching shapes
overlap**, with the same answer on every system.

## Rays, segments and moving spheres

Each returns `true` and fills a `Hit3` with the nearest hit, or returns `false` and leaves it alone.

| Call | Hits |
|------|------|
| `raycast(ray, max_distance, sphere \| box \| plane, hit)` | at a distance 0..`max_distance` along the ray |
| `segment_cast(from, to, sphere \| box, hit)` | a point that moved from `from` to `to` this frame: the first contact on the way |
| `sphere_cast(moving, to, target, hit)` | a sphere moving from its centre to `to` (a shot with a radius) |

`Hit3`:

| Member | Meaning |
|--------|---------|
| `distance` | rays: along the ray, in units of its direction's length; casts: `fraction × |to − from|` |
| `fraction` | casts: of the move, 0..1; rays: `distance / max_distance` (0 when the maximum is 0) |
| `point` | the entry point (`sphere_cast`: the moving sphere's centre at contact) |
| `normal` | unit, out of the shape (planes: facing the ray; `sphere_cast`: from the target to the moving centre); (0, 0, 0) when inside |
| `index` | views: the sphere's index; −1 otherwise |
| `inside` | the start was inside the shape (distance and fraction 0) |

### The edges

Unlike spec 019's 2D queries (where touching is not a hit), these count every closed contact:

| Case | Sphere | Box | Plane |
|------|--------|-----|-------|
| Tangent, grazing | hits (a discriminant of exactly 0 counts) | hits (an edge or a face's plane counts) | — |
| Start inside or on the surface | hit at 0, `inside`, normal (0, 0, 0) | the same | on the plane: hit at 0, the normal facing against the direction |
| Parallel | — | outside a slab: miss; inside it: the other axes decide | miss (even on the plane) |
| Going away, behind | miss | miss | miss |
| Exactly at `max_distance` | hit | hit | hit |
| Beyond `max_distance`; a negative or NaN maximum; a zero or non-finite direction | miss | miss | miss |
| Zero-length segment | a point test: `inside` at fraction 0, or a miss | the same | — |

The box's entering face is the axis with the largest entry (ties: x, then y, then z) and its coordinate is written
exactly into `point`.

## Views over the game's spheres

The game's spheres stay in its own arrays: a `SphereView` reads sphere i at `first + i × stride` and its layers at
`layers + i × layers_stride` (spec 019's box views, for spheres).

| Call | Builds |
|------|--------|
| `sphere_view(spheres, count)` | a plain array, every sphere on all layers |
| `sphere_view(spheres, layers, count)` | with a parallel array of `Layers` |
| `sphere_view(items, count, &T::sphere[, &T::layers])` | the game's structs through member pointers (the layer field may be its own 32-bit enum) |

`SphereFilter{.mask, .ignore}`: only spheres with `detects(mask, layers)`, never index `ignore` (the shooter's own).

| Query | Answers |
|-------|---------|
| `raycast(ray, max, view, hit[, filter])` | the nearest hit (ties: the lowest index) |
| `raycast_all(ray, max, view, hits, capacity[, filter])` | every hit, nearest first (ties by index), the nearest `capacity` written; returns the total, which may be larger |
| `segment_cast(from, to, view, hit[, filter])`, `segment_cast_all(...)` | the same for a moving point |
| `sphere_cast(moving, to, view, hit[, filter])` | the first sphere a moving sphere touches |
| `spheres_overlapping(view, sphere, indices, capacity[, filter])` | the indices of the spheres overlapping one, in index order; returns the total |

## The same bits everywhere

IEEE + − × ÷ in a fixed order and one correctly rounded square root per hit, compiled without fused multiply-add. For
coordinates, radii and distances of magnitude 0 or within 2⁻²⁰…2²⁰ no intermediate is subnormal: the tests compare a
golden table of hit distances bit for bit, with and without flush-to-zero.

## Costs

On an Old 3DS 1,000 ray-sphere tests take 1.91 ms (worst 1.96 ms; `examples/rail` bench, Old 3DS XL, Development build, 2026-12-08, line
`shapes 1000 tests`); budget 2.4 ms, accepted by the maintainer on 2026-12-09 over the spec's 0.2 ms target (spec 042
AC-11). A view query is one test per sphere in the view (no broad phase: keep views to
what can be hit). Sizes: `Sphere` 16 B, `Aabb3` 24 B, `Plane` 16 B, `Hit3` 40 B.

## See also

[collision.md](collision.md) (2D, layers), [curve.md](curve.md) (moving along a path),
[gfx3d.md](gfx3d.md) (`screen_ray`), the [models guide](../guides/models.md#moving-things-in-3d).
