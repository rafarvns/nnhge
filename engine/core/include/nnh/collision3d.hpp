#pragma once
/// @file nnh/collision3d.hpp
/// Tests between 3D shapes (spec 042, decision D72): overlaps of spheres and boxes, rays against spheres, boxes and
/// planes, segments (a point that moved this frame) and moving spheres, and the same queries over strided views of the
/// game's own spheres with spec 019's layer bits. See docs/api/collision3d.md.
///
/// **Experimental in 1.x** (docs/api/stability.md): this header may change in a minor release.
///
/// Edges (FR-10): a tangent ray hits; a start inside a shape hits at distance 0 (`inside`, normal (0, 0, 0)); a ray
/// parallel to a plane misses (even on it); a ray going away misses; a hit exactly at `max_distance` counts; a zero
/// direction, a negative or NaN maximum misses; a zero-length segment is a point test. Touching shapes overlap. Unlike
/// spec 019's 2D queries, which count touching as not hitting.
///
/// Determinism: squared distances are compared (no square root decides an overlap); one correctly rounded square root
/// per hit; IEEE + − × ÷ in a fixed order without fused multiply-add: the same bits on every compiler and on the 3DS.
/// Nothing allocates; nothing keeps state.
///
/// @code
/// nnh::collision::Hit3 hit;
/// if (nnh::collision::segment_cast(shot.previous, shot.position, nnh::collision::sphere_view(drones, n,
///         &Drone::body, &Drone::layers), hit, {.mask = kEnemy}))
///     destroy(hit.index);                  // never passes through, however fast the shot
/// @endcode

#include <cstdint>

#include "nnh/collision.hpp"
#include "nnh/math3d.hpp"

namespace nnh {

/// An axis-aligned box (closed: its faces belong to it).
struct Aabb3 {
    Vec3 min{};
    Vec3 max{};
};
/// A sphere (closed: its surface belongs to it).
struct Sphere {
    Vec3 center{};
    float radius = 0;
};
/// The points p with dot(normal, p) = offset. `normal` unit length (not normalised here).
struct Plane {
    Vec3 normal{0, 1, 0};
    float offset = 0;
};

namespace collision {

/// Where a ray, a segment or a moving sphere hit.
struct Hit3 {
    float distance = 0;  ///< rays: along the ray, in units of its direction's length; casts: fraction × |move|
    float fraction = 0;  ///< casts: of the move, 0..1; rays: distance / max_distance (0 when the maximum is 0)
    Vec3 point{};        ///< the entry point (sphere_cast: the moving sphere's centre at contact)
    Vec3 normal{};       ///< unit, out of the shape (planes: facing the ray); (0, 0, 0) when inside
    int index = -1;      ///< views: the sphere's index in the view
    bool inside = false; ///< the start was inside the shape (distance and fraction 0)
};

// ---- Overlaps (FR-8): closed shapes, so touching overlaps ----

bool contains(const Sphere& s, Vec3 p);
bool contains(const Aabb3& b, Vec3 p);
bool overlaps(const Sphere& a, const Sphere& b);
bool overlaps(const Sphere& s, const Aabb3& b);
bool overlaps(const Aabb3& a, const Aabb3& b);

// ---- Rays (FR-9, FR-10): the nearest hit with 0 ≤ distance ≤ max_distance ----

bool raycast(const Ray3& ray, float max_distance, const Sphere& s, Hit3& hit);
bool raycast(const Ray3& ray, float max_distance, const Aabb3& b, Hit3& hit);
bool raycast(const Ray3& ray, float max_distance, const Plane& p, Hit3& hit);

// ---- Casts: a point that moved this frame from → to, a sphere that moved ----

bool segment_cast(Vec3 from, Vec3 to, const Sphere& s, Hit3& hit);
bool segment_cast(Vec3 from, Vec3 to, const Aabb3& b, Hit3& hit);
/// `moving` going from its centre to `to` against `target` (a shot with a radius): the first contact.
bool sphere_cast(const Sphere& moving, Vec3 to, const Sphere& target, Hit3& hit);

// ---- Views over the game's spheres (FR-11): spec 019's box views, for spheres ----

/// The game's spheres where they are, never copied: sphere i at `first + i * stride` bytes, its layer set at
/// `layers + i * layers_stride` (layers null: every sphere on all layers). Valid while the game's array is.
struct SphereView {
    const void* first = nullptr;
    int count = 0;
    int stride = static_cast<int>(sizeof(Sphere));
    const void* layers = nullptr;
    int layers_stride = static_cast<int>(sizeof(Layers));
};

inline SphereView sphere_view(const Sphere* spheres, int count) { return {spheres, count}; }
inline SphereView sphere_view(const Sphere* spheres, const Layers* layers, int count) {
    return {spheres, count, static_cast<int>(sizeof(Sphere)), layers};
}
/// A view of the game's own structs: `sphere_view(drones, n, &Drone::body, &Drone::layers)` (layers may be omitted; the
/// field may be the game's own 32-bit layer enum).
template <typename T, typename L = Layers>
SphereView sphere_view(const T* items, int count, Sphere T::*sphere, L T::*layers = nullptr) {
    static_assert(sizeof(L) == sizeof(Layers), "a layer field must be 32 bits");
    if (items == nullptr) return {nullptr, count};
    return {&(items->*sphere), count, static_cast<int>(sizeof(T)), layers ? &(items->*layers) : nullptr,
            static_cast<int>(sizeof(T))};
}

/// What a view query looks at: spheres with detects(mask, layers), never index `ignore`.
struct SphereFilter {
    Layers mask = kAllLayers;
    int ignore = -1;
};

/// The nearest hit (ties: the lowest index).
bool raycast(const Ray3& ray, float max_distance, const SphereView& v, Hit3& hit, const SphereFilter& f = {});
/// Every hit, nearest first (ties: lowest index), at most `capacity` written. @return the total, which may be larger.
int raycast_all(const Ray3& ray, float max_distance, const SphereView& v, Hit3* hits, int capacity,
                const SphereFilter& f = {});
bool segment_cast(Vec3 from, Vec3 to, const SphereView& v, Hit3& hit, const SphereFilter& f = {});
int segment_cast_all(Vec3 from, Vec3 to, const SphereView& v, Hit3* hits, int capacity, const SphereFilter& f = {});
bool sphere_cast(const Sphere& moving, Vec3 to, const SphereView& v, Hit3& hit, const SphereFilter& f = {});
/// The indices of the spheres overlapping `s`, in index order, at most `capacity` written. @return the total.
int spheres_overlapping(const SphereView& v, const Sphere& s, int* indices, int capacity, const SphereFilter& f = {});

} // namespace collision
} // namespace nnh
