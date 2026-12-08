// The segment pyramid (spec 042 FR-1; T1.2): through every point (open and closed), the tangent against a difference
// quotient, and far from the origin the steps keep their size (the first game's rounding trap).

#include <cmath>

#include "curve_fixtures.hpp"
#include "test.hpp"

using curve_test::dist;

NNH_TEST(curve_passes_through_every_point) {
    const nnh::Curve3 open = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    for (int i = 0; i < curve_test::kUnevenCount; ++i) CHECK(dist(open.position_at_param(float(i)), open.point(i)) < 1e-4);
    CHECK(dist(open.position_at(0.0f), curve_test::kUneven[0]) < 1e-4);
    CHECK(dist(open.position_at(open.length()), curve_test::kUneven[5]) < 1e-4);
    for (int i = 0; i < curve_test::kUnevenCount; ++i)
        CHECK(dist(open.position_at(open.point_distance(i)), open.point(i)) < 1e-3);
    const nnh::Curve3 loop = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    for (int i = 0; i < curve_test::kLoopCount; ++i) CHECK(dist(loop.position_at_param(float(i)), loop.point(i)) < 1e-4);
    CHECK(dist(loop.position_at_param(4.9999f), loop.point(0)) < 1e-2); // the last segment closes the loop
}

NNH_TEST(curve_tangent_matches_a_difference_quotient) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    for (int i = 1; i < 500; ++i) {
        const float t = 5.0f * float(i) / 500.0f;
        const float h = 1e-3f;
        const nnh::Vec3 a = c.position_at_param(t - h), b = c.position_at_param(t + h);
        const double l = dist(a, b);
        const nnh::Vec3 tan = c.tangent_at_param(t);
        const double cosine = ((double(b.x) - a.x) * tan.x + (double(b.y) - a.y) * tan.y + (double(b.z) - a.z) * tan.z) / l;
        CHECK(cosine > 0.9999);
        CHECK(std::fabs(nnh::length(tan) - 1.0f) < 1e-5f);
    }
}

NNH_TEST(curve_far_from_the_origin_keeps_its_steps) {
    // The uneven path moved to about 5,000 units from the origin: equal distance steps stay equal (local terms).
    nnh::Vec3 far[curve_test::kUnevenCount];
    for (int i = 0; i < curve_test::kUnevenCount; ++i) far[i] = curve_test::kUneven[i] + nnh::Vec3{5000, -3000, -4000};
    const nnh::Curve3 c = curve_test::make(far, curve_test::kUnevenCount);
    const nnh::Curve3 home = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    CHECK(std::fabs(c.length() - home.length()) < home.length() * 1e-4f);
    const float step = 0.25f;
    double worst = 0;
    for (float s = 99.0f; s < 104.0f; s += step) {
        const double l = dist(c.position_at(s), c.position_at(s + step));
        const double e = std::fabs(l - step) / step;
        worst = e > worst ? e : worst;
    }
    CHECK(worst < 0.02); // float positions near 5,000 round to 5e-4: 0.2 % of a 0.25 step, far from the 5 % of world terms
}
