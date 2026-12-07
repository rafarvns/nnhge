// Angles (spec 037 FR-5; T3.3): the short way round, results kept in (-pi, pi], landing across the wrap.

#include "nnh/smooth.hpp"
#include "test.hpp"

#include <cmath>

namespace {
constexpr float kPi = 3.14159274f;
bool in_range(float a) { return a > -kPi && a <= kPi; }
bool near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }
} // namespace

NNH_TEST(angle_difference_short_way) {
    CHECK(nnh::angle_difference(0.0f, 1.0f) == 1.0f);
    CHECK(nnh::angle_difference(1.0f, 0.0f) == -1.0f);
    CHECK(near(nnh::angle_difference(3.0f, -3.0f), 2.0f * kPi - 6.0f)); // across the wrap: forwards, not -6
    CHECK(near(nnh::angle_difference(-3.0f, 3.0f), 6.0f - 2.0f * kPi));
    CHECK(nnh::angle_difference(0.0f, kPi) == kPi); // the half turn is +pi, never -pi
    CHECK(nnh::angle_difference(0.0f, -kPi) == kPi);
    CHECK(near(nnh::angle_difference(0.0f, 100.0f), 100.0f - 32.0f * kPi, 1e-4f)); // many turns
    CHECK(nnh::angle_difference(2.0f, 2.0f) == 0.0f);
    CHECK(nnh::angle_difference(0.0f, 1.0e30f) == 0.0f); // defined, not a crash
    static_assert(nnh::angle_difference(0.5f, 0.75f) == 0.25f);
}

NNH_TEST(smooth_angle_across_the_wrap) {
    float a = 3.0f; // just below +pi; the target is just above -pi: 0.283 rad away the short way
    const float target = -3.0f;
    int landed_at = -1;
    bool crossed = false;
    for (int frame = 1; frame <= 1000; ++frame) {
        const float before = a;
        a = nnh::smooth_angle(a, target, 0.2f);
        CHECK(in_range(a));
        CHECK(std::fpclassify(a) != FP_SUBNORMAL);
        if (before > 0 && a < 0) crossed = true;
        CHECK(std::fabs(a) >= 2.99f); // never the long way through 0
        if (a == target && landed_at < 0) landed_at = frame;
        if (landed_at >= 0) CHECK(a == target);
    }
    CHECK(crossed);
    CHECK(landed_at > 0 && landed_at < 80);
}

NNH_TEST(approach_angle_takes_the_short_way) {
    float a = -3.0f;
    int frames = 0;
    while (a != 3.0f && frames < 100) {
        a = nnh::approach_angle(a, 3.0f, 0.05f);
        CHECK(in_range(a));
        CHECK(std::fabs(a) >= 2.99f);
        ++frames;
    }
    CHECK(a == 3.0f);
    CHECK(frames == 6); // 0.283 rad at 0.05 per frame
    CHECK(nnh::approach_angle(0.0f, 1.0f, 0.25f) == 0.25f);
    CHECK(nnh::approach_angle(0.0f, -1.0f, 0.25f) == -0.25f);
    CHECK(nnh::approach_angle(0.9f, 1.0f, 0.25f) == 1.0f);
}

NNH_TEST(angle_results_stay_in_range) {
    for (int i = -400; i <= 400; ++i) {
        const float from = static_cast<float>(i) * 0.37f;
        for (int j = -7; j <= 7; ++j) {
            const float to = static_cast<float>(j) * 1.3f;
            CHECK(in_range(nnh::angle_difference(from, to)));
            CHECK(in_range(nnh::approach_angle(from, to, 0.1f)));
            CHECK(in_range(nnh::smooth_angle(from, to, 0.3f)));
        }
    }
    // A target outside the range is answered inside it.
    CHECK(near(nnh::approach_angle(0.1f, 2.0f * kPi + 0.1f, 1.0f), 0.1f));
    CHECK(near(nnh::smooth_angle(0.1f, 2.0f * kPi + 0.1f, 0.5f), 0.1f));
}
