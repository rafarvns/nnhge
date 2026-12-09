// Overlaps of 3D shapes (spec 042 FR-8): closed shapes compared by squared distances (no square root decides), so
// touching overlaps on every system. -ffp-contract=off.

#include "nnh/collision3d.hpp"

namespace nnh::collision {
namespace {

// The squared distance from p to the box (0 inside), per axis in the order x, y, z.
float box_distance_squared(const Aabb3& b, Vec3 p) {
    float sum = 0.0f;
    const float pc[3] = {p.x, p.y, p.z}, lo[3] = {b.min.x, b.min.y, b.min.z}, hi[3] = {b.max.x, b.max.y, b.max.z};
    for (int a = 0; a < 3; ++a) {
        float d = 0.0f;
        if (pc[a] < lo[a]) d = lo[a] - pc[a];
        else if (pc[a] > hi[a]) d = pc[a] - hi[a];
        sum = sum + d * d;
    }
    return sum;
}

} // namespace

bool contains(const Sphere& s, Vec3 p) { return length_squared(p - s.center) <= s.radius * s.radius; }

bool contains(const Aabb3& b, Vec3 p) {
    return p.x >= b.min.x && p.x <= b.max.x && p.y >= b.min.y && p.y <= b.max.y && p.z >= b.min.z && p.z <= b.max.z;
}

bool overlaps(const Sphere& a, const Sphere& b) {
    const float r = a.radius + b.radius;
    return length_squared(a.center - b.center) <= r * r;
}

bool overlaps(const Sphere& s, const Aabb3& b) { return box_distance_squared(b, s.center) <= s.radius * s.radius; }

bool overlaps(const Aabb3& a, const Aabb3& b) {
    return a.min.x <= b.max.x && b.min.x <= a.max.x && a.min.y <= b.max.y && b.min.y <= a.max.y &&
           a.min.z <= b.max.z && b.min.z <= a.max.z;
}

} // namespace nnh::collision
