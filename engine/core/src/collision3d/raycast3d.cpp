// Rays against spheres, boxes and planes (spec 042 FR-9, FR-10, D72). Sphere: the quadratic with m = o − c,
// b = m·d, c' = m·m − r² (c' ≤ 0 inside; a discriminant of exactly 0, a tangent, hits). Box: closed slabs, the entering
// axis by the larger entry (ties x, then y, then z), the face coordinate written exactly. Plane: denom = n·d, parallel
// misses. One correctly rounded square root per hit; -ffp-contract=off.

#include "collision3d/shapes3d.hpp"
#include "math3d/math3d_internal.hpp"

namespace nnh::collision {
namespace {

float axis(Vec3 v, int a) { return a == 0 ? v.x : (a == 1 ? v.y : v.z); }

void set_axis(Vec3& v, int a, float f) {
    if (a == 0) v.x = f;
    else if (a == 1) v.y = f;
    else v.z = f;
}

// A ray's checks shared by every shape: a usable direction, a maximum that is a number ≥ 0.
bool usable_ray(const Ray3& ray, float max_distance) {
    return !(max_distance < 0.0f) && max_distance == max_distance &&
           ::nnh::detail::usable(dot(ray.direction, ray.direction));
}

void hit_inside(const Ray3& ray, Hit3& hit) {
    hit = Hit3{};
    hit.point = ray.origin;
    hit.inside = true;
}

void finish(float max_distance, float t, Hit3& hit) {
    hit.distance = t;
    hit.fraction = max_distance > 0.0f ? t / max_distance : 0.0f;
    hit.index = -1;
    hit.inside = false;
}

} // namespace

Vec3 detail3d::unit_or_zero(Vec3 v) {
    const float l2 = dot(v, v);
    if (!::nnh::detail::usable(l2)) return {};
    const float l = ::nnh::detail::sqrt_ieee(l2);
    return {v.x / l, v.y / l, v.z / l};
}

bool raycast(const Ray3& ray, float max_distance, const Sphere& s, Hit3& hit) {
    if (!usable_ray(ray, max_distance)) return false;
    const Vec3 d = ray.direction;
    const Vec3 m = ray.origin - s.center;
    const float dd = dot(d, d);
    const float b = dot(m, d);
    const float c = dot(m, m) - s.radius * s.radius;
    if (c <= 0.0f) { // the start is inside or on the surface
        hit_inside(ray, hit);
        return true;
    }
    if (b > 0.0f) return false; // outside and going away
    const float disc = b * b - dd * c;
    if (disc < 0.0f) return false;
    const float t = (-b - ::nnh::detail::sqrt_ieee(disc)) / dd;
    if (!(t <= max_distance)) return false;
    hit.point = ray.origin + d * t;
    hit.normal = detail3d::unit_or_zero(hit.point - s.center);
    finish(max_distance, t, hit);
    return true;
}

bool raycast(const Ray3& ray, float max_distance, const Aabb3& box, Hit3& hit) {
    if (!usable_ray(ray, max_distance)) return false;
    float t_near = 0.0f, t_far = 0.0f;
    int entering = -1;
    bool any = false;
    for (int a = 0; a < 3; ++a) {
        const float o = axis(ray.origin, a), d = axis(ray.direction, a);
        const float lo = axis(box.min, a), hi = axis(box.max, a);
        if (!::nnh::detail::usable(d * d)) { // parallel to this slab: the origin must be inside it
            if (o < lo || o > hi) return false;
            continue;
        }
        float t1 = (lo - o) / d, t2 = (hi - o) / d;
        if (t1 > t2) {
            const float swap = t1;
            t1 = t2;
            t2 = swap;
        }
        if (!any || t1 > t_near) {
            t_near = t1;
            entering = a;
        }
        if (!any || t2 < t_far) t_far = t2;
        any = true;
        if (t_near > t_far) return false;
    }
    if (t_far < 0.0f) return false; // behind
    if (t_near <= 0.0f) {           // the start is inside or on a face
        hit_inside(ray, hit);
        return true;
    }
    if (t_near > max_distance) return false;
    hit.point = ray.origin + ray.direction * t_near;
    const bool positive = axis(ray.direction, entering) > 0.0f;
    set_axis(hit.point, entering, positive ? axis(box.min, entering) : axis(box.max, entering));
    hit.normal = Vec3{};
    set_axis(hit.normal, entering, positive ? -1.0f : 1.0f);
    finish(max_distance, t_near, hit);
    return true;
}

bool raycast(const Ray3& ray, float max_distance, const Plane& p, Hit3& hit) {
    if (!usable_ray(ray, max_distance)) return false;
    const float denom = dot(p.normal, ray.direction);
    if (!::nnh::detail::usable(denom * denom)) return false; // parallel, even on the plane
    const float side = dot(p.normal, ray.origin) - p.offset;
    const float t = side == 0.0f ? 0.0f : -side / denom;
    if (t < 0.0f || t > max_distance) return false;
    hit.point = ray.origin + ray.direction * t;
    hit.normal = denom < 0.0f ? p.normal : -p.normal;
    finish(max_distance, t, hit);
    return true;
}

} // namespace nnh::collision
