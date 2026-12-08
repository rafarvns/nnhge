// Segments and moving spheres (spec 042 FR-9, FR-10): a point that moved this frame is the ray from → to with maximum
// 1 (so a fast shot never tunnels); a zero-length move is a point test; a moving sphere is a ray against the sphere of
// the summed radius. -ffp-contract=off.

#include "collision3d/shapes3d.hpp"
#include "math3d/math3d_internal.hpp"

namespace nnh::collision {
namespace {

// The ray's hit turned into a cast's: the fraction of the move and the distance travelled.
void as_cast(Vec3 move, Hit3& hit) {
    hit.fraction = hit.distance;
    hit.distance = hit.fraction == 0.0f ? 0.0f : hit.fraction * length(move);
}

bool point_hit(Vec3 from, bool inside, Hit3& hit) {
    if (!inside) return false;
    hit = Hit3{};
    hit.point = from;
    hit.inside = true;
    return true;
}

} // namespace

bool segment_cast(Vec3 from, Vec3 to, const Sphere& s, Hit3& hit) {
    const Vec3 move = to - from;
    if (!::nnh::detail::usable(dot(move, move))) return point_hit(from, contains(s, from), hit);
    if (!raycast(Ray3{from, move}, 1.0f, s, hit)) return false;
    as_cast(move, hit);
    return true;
}

bool segment_cast(Vec3 from, Vec3 to, const Aabb3& b, Hit3& hit) {
    const Vec3 move = to - from;
    if (!::nnh::detail::usable(dot(move, move))) return point_hit(from, contains(b, from), hit);
    if (!raycast(Ray3{from, move}, 1.0f, b, hit)) return false;
    as_cast(move, hit);
    return true;
}

bool sphere_cast(const Sphere& moving, Vec3 to, const Sphere& target, Hit3& hit) {
    const Sphere grown{target.center, moving.radius + target.radius};
    if (!segment_cast(moving.center, to, grown, hit)) return false;
    // The point is the moving sphere's centre at contact; the normal points from the target to it.
    hit.normal = hit.inside ? Vec3{} : detail3d::unit_or_zero(hit.point - target.center);
    return true;
}

} // namespace nnh::collision
