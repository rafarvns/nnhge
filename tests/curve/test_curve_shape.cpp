// The shape of the curve on the uneven path (spec 042 FR-1; T1.3, AC-1): the unit tangent never reverses between
// 10,000 neighbouring samples, and the curve does not cross itself (no cusp, no loop).

#include "curve_fixtures.hpp"
#include "test.hpp"

using curve_test::dist;

NNH_TEST(curve_tangent_never_reverses) {
    for (int closed = 0; closed < 2; ++closed) {
        const nnh::Curve3 c = closed ? curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true)
                                     : curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
        nnh::Vec3 prev = c.tangent_at(0.0f);
        for (int i = 1; i <= 10000; ++i) {
            const nnh::Vec3 t = c.tangent_at(c.length() * float(i) / 10000.0f);
            CHECK(nnh::dot(prev, t) > 0.5f);
            prev = t;
        }
    }
}

NNH_TEST(curve_does_not_cross_itself) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    constexpr int n = 2000;
    static nnh::Vec3 p[n + 1];
    const double step = double(c.length()) / n;
    for (int i = 0; i <= n; ++i) p[i] = c.position_at(float(step * i));
    double closest = 1e30;
    for (int i = 0; i <= n; ++i) {
        for (int j = i + 8; j <= n; ++j) { // samples 8 steps or more apart along the curve
            const double d = dist(p[i], p[j]);
            closest = d < closest ? d : closest;
        }
    }
    CHECK(closest > 2.0 * step); // a crossing or a cusp would bring two far-apart samples together
}
