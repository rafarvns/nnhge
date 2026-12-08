// Queries over the game's spheres (spec 042 FR-11): spec 019's strided views and layer rule, for spheres. The nearest
// hit (ties: the lowest index), every hit sorted into the caller's array (the nearest `capacity` kept, the total
// returned), the spheres overlapping one. No allocation. -ffp-contract=off.

#include <cstring>

#include "collision3d/shapes3d.hpp"

namespace nnh::collision {
namespace {

Sphere sphere_at(const SphereView& v, int i) {
    Sphere s;
    std::memcpy(&s, static_cast<const unsigned char*>(v.first) + static_cast<long>(i) * v.stride, sizeof s);
    return s;
}

bool wanted(const SphereView& v, int i, const SphereFilter& f) {
    if (i == f.ignore) return false;
    if (v.layers == nullptr) return f.mask != kNoLayers;
    Layers l;
    std::memcpy(&l, static_cast<const unsigned char*>(v.layers) + static_cast<long>(i) * v.layers_stride, sizeof l);
    return detects(f.mask, l);
}

bool nearer(const Hit3& a, const Hit3& b) { return a.distance < b.distance || (a.distance == b.distance && a.index < b.index); }

// Inserts `h` into the sorted hits[0..n) (at most `capacity`); returns the new count.
int insert(Hit3* hits, int n, int capacity, const Hit3& h) {
    if (capacity <= 0 || hits == nullptr) return n;
    if (n == capacity && !nearer(h, hits[n - 1])) return n;
    int at = n < capacity ? n : capacity - 1;
    while (at > 0 && nearer(h, hits[at - 1])) {
        hits[at] = hits[at - 1];
        --at;
    }
    hits[at] = h;
    return n < capacity ? n + 1 : n;
}

// Runs `test(sphere, hit)` over the view: the nearest hit, or all of them.
template <typename Test>
bool first_of(const SphereView& v, const SphereFilter& f, Hit3& out, Test test) {
    bool found = false;
    Hit3 h;
    for (int i = 0; i < v.count && v.first != nullptr; ++i) {
        if (!wanted(v, i, f) || !test(sphere_at(v, i), h)) continue;
        h.index = i;
        if (!found || nearer(h, out)) out = h;
        found = true;
    }
    return found;
}

template <typename Test>
int all_of(const SphereView& v, const SphereFilter& f, Hit3* hits, int capacity, Test test) {
    int total = 0, kept = 0;
    Hit3 h;
    for (int i = 0; i < v.count && v.first != nullptr; ++i) {
        if (!wanted(v, i, f) || !test(sphere_at(v, i), h)) continue;
        h.index = i;
        kept = insert(hits, kept, capacity, h);
        ++total;
    }
    return total;
}

} // namespace

bool raycast(const Ray3& ray, float max_distance, const SphereView& v, Hit3& hit, const SphereFilter& f) {
    return first_of(v, f, hit, [&](const Sphere& s, Hit3& h) { return raycast(ray, max_distance, s, h); });
}

int raycast_all(const Ray3& ray, float max_distance, const SphereView& v, Hit3* hits, int capacity,
                const SphereFilter& f) {
    return all_of(v, f, hits, capacity, [&](const Sphere& s, Hit3& h) { return raycast(ray, max_distance, s, h); });
}

bool segment_cast(Vec3 from, Vec3 to, const SphereView& v, Hit3& hit, const SphereFilter& f) {
    return first_of(v, f, hit, [&](const Sphere& s, Hit3& h) { return segment_cast(from, to, s, h); });
}

int segment_cast_all(Vec3 from, Vec3 to, const SphereView& v, Hit3* hits, int capacity, const SphereFilter& f) {
    return all_of(v, f, hits, capacity, [&](const Sphere& s, Hit3& h) { return segment_cast(from, to, s, h); });
}

bool sphere_cast(const Sphere& moving, Vec3 to, const SphereView& v, Hit3& hit, const SphereFilter& f) {
    return first_of(v, f, hit, [&](const Sphere& s, Hit3& h) { return sphere_cast(moving, to, s, h); });
}

int spheres_overlapping(const SphereView& v, const Sphere& s, int* indices, int capacity, const SphereFilter& f) {
    int total = 0;
    for (int i = 0; i < v.count && v.first != nullptr; ++i) {
        if (!wanted(v, i, f) || !overlaps(sphere_at(v, i), s)) continue;
        if (indices != nullptr && total < capacity) indices[total] = i;
        ++total;
    }
    return total;
}

} // namespace nnh::collision
