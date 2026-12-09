// Moving by distance (spec 042 FR-2, FR-7; T1.3, AC-1): equal steps within 0.1 % on the uneven path, the length against
// a dense integration, the closed loop, param ↔ distance, sample densities 8 and 64, clamping and wrapping, and the
// golden sum with the same bits plain and under flush-to-zero.

#include <cmath>
#include <limits>

#include "curve_fixtures.hpp"
#include "nnh/floats.hpp"
#include "test.hpp"

using curve_test::dist;

namespace {

// The worst relative error of `steps` equal distance steps, each measured by 64 chords between the raw parameters of
// its ends (the true arc length of the step, independent of the table).
double worst_step_error(const nnh::Curve3& c, int steps) {
    const double step = double(c.length()) / steps;
    double worst = 0;
    float t0 = c.param_at(0.0f);
    for (int i = 1; i <= steps; ++i) {
        // A closed curve's last step ends at the join (parameter segment_count(), which wraps to 0).
        const float t1 = c.closed() && i == steps ? float(c.segment_count()) : c.param_at(float(step * i));
        const double arc = curve_test::arc_by_chords(c, t0, t1, 64);
        const double e = std::fabs(arc - step) / step;
        worst = e > worst ? e : worst;
        t0 = t1;
    }
    return worst;
}

std::uint32_t golden_sum(const nnh::Curve3& c) {
    nnh::Checksum sum;
    sum.add(c.length());
    for (int i = 0; i <= 400; ++i) {
        const float s = c.length() * float(i) / 400.0f;
        curve_test::feed(sum, c.position_at(s));
        curve_test::feed(sum, c.tangent_at(s));
        const nnh::CurveFrame f = c.frame_at(s);
        curve_test::feed(sum, f.up);
        curve_test::feed(sum, f.right);
        sum.add(c.param_at(s));
        sum.add(c.distance_at_param(float(i) / 80.0f));
    }
    return sum.value();
}

} // namespace

NNH_TEST(curve_equal_steps_within_a_tenth_of_a_percent) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    CHECK(worst_step_error(c, 1000) < 1e-3);
}

NNH_TEST(curve_length_matches_dense_integration) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    double total = 0;
    for (int s = 0; s < c.segment_count(); ++s) total += curve_test::arc_by_chords(c, s, s + 1, 20000);
    CHECK(std::fabs(total - c.length()) / total < 1e-3);
    for (int i = 1; i <= c.segment_count(); ++i) CHECK(c.point_distance(i) > c.point_distance(i - 1));
}

NNH_TEST(curve_closed_returns_to_its_start) {
    const nnh::Curve3 c = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    CHECK(dist(c.position_at(c.length()), c.point(0)) < 1e-4);
    CHECK(curve_test::same_bits(c.position_at(c.length()), c.position_at(0.0f)));
    CHECK(dist(c.position_at(c.length() - 0.01f), c.point(0)) < 0.02);
    CHECK(worst_step_error(c, 1000) < 1e-3);
    // The tangent is continuous across the join.
    const nnh::Vec3 a = c.tangent_at(c.length() - 1e-3f), b = c.tangent_at(0.0f);
    CHECK(nnh::dot(a, b) > 0.999f);
}

NNH_TEST(curve_param_and_distance_agree) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    for (int i = 0; i <= 300; ++i) {
        const float s = c.length() * float(i) / 300.0f;
        const float t = c.param_at(s);
        CHECK(dist(c.position_at_param(t), c.position_at(s)) < 1e-4);
        CHECK(nnh::dot(c.tangent_at_param(t), c.tangent_at(s)) > 0.99999f);
        CHECK(std::fabs(c.distance_at_param(t) - s) < 2e-3f);
    }
}

NNH_TEST(curve_samples_8_and_64) {
    const nnh::Curve3 c8 = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount, false, 8);
    const nnh::Curve3 c64 = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount, false, 64);
    CHECK(c8.valid() && c64.valid());
    CHECK(worst_step_error(c64, 1000) < 1e-3);
    // Measured 2026-12-08 on this path (curve.md's table): S = 8 0.36 %, 16 0.044 %, 32 0.020 %, 64 0.018 %.
    CHECK(worst_step_error(c8, 1000) < 5e-3);
    const nnh::Curve3 c16 = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount, false, 16);
    CHECK(worst_step_error(c16, 1000) < 1e-3);
    CHECK(std::fabs(c8.length() - c64.length()) < c64.length() * 1e-3f);
}

NNH_TEST(curve_clamps_and_wraps) {
    const nnh::Curve3 open = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    CHECK(curve_test::same_bits(open.position_at(-5.0f), open.position_at(0.0f)));
    CHECK(curve_test::same_bits(open.position_at(open.length() + 9.0f), open.position_at(open.length())));
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    CHECK(curve_test::same_bits(open.position_at(nan), open.position_at(0.0f)));
    CHECK(curve_test::same_bits(open.position_at(inf), open.position_at(0.0f)));
    CHECK(curve_test::same_bits(open.position_at_param(-1.0f), open.position_at_param(0.0f)));
    CHECK(curve_test::same_bits(open.position_at_param(99.0f), open.position_at_param(5.0f)));
    const nnh::Curve3 loop = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    const float l = loop.length();
    CHECK(dist(loop.position_at(l + 10.0f), loop.position_at(10.0f)) < 1e-3);
    CHECK(dist(loop.position_at(-10.0f), loop.position_at(l - 10.0f)) < 1e-3);
    CHECK(dist(loop.position_at(3.0f * l + 1.0f), loop.position_at(1.0f)) < 1e-3);
    CHECK(curve_test::same_bits(loop.position_at(1e30f), loop.position_at(0.0f))); // beyond 2²³ laps
    CHECK(dist(loop.position_at_param(6.5f), loop.position_at_param(1.5f)) < 1e-4);
}

NNH_TEST(curve_goldens_same_bits_under_flush) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    const nnh::Curve3 loop = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    const std::uint32_t plain = golden_sum(c) ^ golden_sum(loop);
    std::uint32_t flushed = 0;
    {
        const nnh::floats::FlushScope console;
        const nnh::Curve3 c2 = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
        const nnh::Curve3 loop2 = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
        flushed = golden_sum(c2) ^ golden_sum(loop2);
    }
    CHECK(plain == flushed);
    if (plain != 0xAD36DDF5u) std::printf("curve golden %08X\n", static_cast<unsigned>(plain));
    CHECK(plain == 0xAD36DDF5u); // recorded on the PC (GCC 15, pc-debug); Linux and the console must match
}
