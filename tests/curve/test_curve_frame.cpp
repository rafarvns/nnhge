// The frame along a curve (spec 042 FR-3; T2.1, AC-2): unit and perpendicular at 1,000 distances, never flipping
// between neighbours, and the documented basis where the path runs straight along the reference up.

#include <cmath>

#include "curve_fixtures.hpp"
#include "test.hpp"

namespace {

bool unit(nnh::Vec3 v) { return std::fabs(nnh::length(v) - 1.0f) < 1e-5f; }
bool perpendicular(nnh::Vec3 a, nnh::Vec3 b) { return std::fabs(nnh::dot(a, b)) < 1e-5f; }
bool finite(nnh::Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

void check_basis(const nnh::CurveFrame& f) {
    CHECK(finite(f.forward) && finite(f.up) && finite(f.right));
    CHECK(unit(f.forward) && unit(f.up) && unit(f.right));
    CHECK(perpendicular(f.forward, f.up) && perpendicular(f.forward, f.right) && perpendicular(f.up, f.right));
    const nnh::Vec3 back = nnh::cross(f.right, f.up); // look_rotation's rule: right × up = backward
    CHECK(nnh::dot(back, f.forward) < -0.9999f);
}

} // namespace

NNH_TEST(curve_frame_is_orthonormal) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    for (int i = 0; i <= 1000; ++i) {
        const float s = c.length() * float(i) / 1000.0f;
        const nnh::CurveFrame f = c.frame_at(s);
        check_basis(f);
        CHECK(curve_test::same_bits(f.position, c.position_at(s)));
        CHECK(curve_test::same_bits(f.forward, c.tangent_at(s)) || nnh::dot(f.forward, c.tangent_at(s)) > 0.99999f);
        CHECK(nnh::dot(f.up, nnh::Vec3{0, 1, 0}) > 0.0f); // the reference up's side
    }
}

NNH_TEST(curve_frame_never_flips) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    nnh::CurveFrame prev = c.frame_at(0.0f);
    for (int i = 1; i <= 1000; ++i) {
        const nnh::CurveFrame f = c.frame_at(c.length() * float(i) / 1000.0f);
        CHECK(nnh::dot(prev.up, f.up) > 0.5f && nnh::dot(prev.right, f.right) > 0.5f);
        prev = f;
    }
}

NNH_TEST(curve_frame_vertical_stretch_is_documented) {
    const nnh::Curve3 c = curve_test::make(curve_test::kClimb, curve_test::kClimbCount);
    const float mid = c.point_distance(3); // halfway up the climb: forward is +y exactly or nearly
    for (int i = -20; i <= 20; ++i) check_basis(c.frame_at(mid + float(i) * 0.5f));
    // Straight up: up turns to +z (look_rotation's rule: looking along +y, north is +z), right stays +x.
    const nnh::CurveFrame f = c.frame_at(mid);
    CHECK(std::fabs(f.forward.x) < 1e-6f && std::fabs(f.forward.z) < 1e-6f); // the case really is vertical
    CHECK(f.up.z > 0.999f);
    CHECK(f.right.x > 0.999f);
    // A reference up along z on a path along z: never NaN (the +y fallback).
    const nnh::Vec3 line[] = {{0, 0, 0}, {0, 0, -10}, {0, 0, -20}, {0, 0, -30}};
    const nnh::Result<nnh::Curve3> z = nnh::Curve3::create({.points = line, .count = 4, .up = {0, 0, 1}});
    CHECK(z.ok());
    const nnh::CurveFrame g = z.value().frame_at(15.0f);
    check_basis(g);
    CHECK(g.up.y > 0.999f);
}

NNH_TEST(curve_frame_follows_another_reference_up) {
    // A path in the x-y plane with +z as the reference: up is +z (perpendicular to the path).
    const nnh::Vec3 p[] = {{0, 0, 0}, {10, 0, 0}, {20, 5, 0}, {30, 5, 0}};
    const nnh::Result<nnh::Curve3> c = nnh::Curve3::create({.points = p, .count = 4, .up = {0, 0, 2}});
    CHECK(c.ok());
    for (int i = 0; i <= 50; ++i) {
        const nnh::CurveFrame f = c.value().frame_at(c.value().length() * float(i) / 50.0f);
        check_basis(f);
        CHECK(f.up.z > 0.9999f);
    }
}
