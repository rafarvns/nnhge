// The nearest point (spec 042 FR-4; T2.2, AC-2): points sampled from the curve round-trip within the tolerance, points
// off the curve match a brute-force scan, and the windowed form agrees inside its window.

#include <cmath>

#include "curve_fixtures.hpp"
#include "test.hpp"

using curve_test::dist;

namespace {

float tolerance(const nnh::Curve3& c) { return 1e-3f > c.length() * 1e-5f ? 1e-3f : c.length() * 1e-5f; }

// The closest distance to `p` over 200,000 evenly spaced points of the curve.
double brute_force(const nnh::Curve3& c, nnh::Vec3 p) {
    double best = 1e30;
    const int n = 200000;
    for (int i = 0; i <= n; ++i) {
        const double d = dist(c.position_at_param(float(double(c.segment_count()) * i / n)), p);
        best = d < best ? d : best;
    }
    return best;
}

} // namespace

NNH_TEST(curve_nearest_round_trips_sampled_points) {
    for (int closed = 0; closed < 2; ++closed) {
        const nnh::Curve3 c = closed ? curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true)
                                     : curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
        for (int i = 0; i < 500; ++i) {
            const float s = c.length() * (float(i) + 0.37f) / 500.0f;
            const float found = c.nearest(c.position_at(s));
            float error = std::fabs(found - s);
            if (closed) error = error < c.length() - error ? error : c.length() - error;
            CHECK(error <= tolerance(c));
        }
    }
}

NNH_TEST(curve_nearest_matches_brute_force_off_the_curve) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    const nnh::Vec3 probes[] = {{3, 2, -50}, {-4, 1, -100.5f}, {20, 0, -250}, {60, 15, -330}, {0, -5, 20}, {2, 0, -150}};
    for (nnh::Vec3 p : probes) {
        const double best = brute_force(c, p);
        const double found = dist(c.position_at(c.nearest(p)), p);
        CHECK(found <= best + 2e-3);
    }
}

NNH_TEST(curve_nearest_window_agrees_inside) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    for (int i = 1; i < 100; ++i) {
        const float s = c.length() * float(i) / 100.0f;
        const nnh::Vec3 p = c.position_at(s) + nnh::Vec3{0.5f, 0.3f, 0};
        const float whole = c.nearest(p);
        const float windowed = c.nearest(p, s + 2.0f, 10.0f);
        CHECK(dist(c.position_at(whole), p) + 1e-3 >= dist(c.position_at(windowed), p) - 1e-3);
        CHECK(std::fabs(windowed - s) < 10.0f);
    }
    // A window that misses the true point answers inside the window.
    const float far = c.nearest(c.position_at(10.0f), 200.0f, 5.0f);
    CHECK(far > 190.0f && far < 210.0f);
    // Closed curves search across the join.
    const nnh::Curve3 loop = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    const float found = loop.nearest(loop.position_at(1.0f), loop.length() - 2.0f, 5.0f);
    CHECK(std::fabs(found - 1.0f) <= tolerance(loop));
}
