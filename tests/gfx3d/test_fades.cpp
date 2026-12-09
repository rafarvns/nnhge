// Spec 040 FR-9, FR-10 (T1.3): the fades' linear {k, c} pairs (factor = clamp01(view z × k + c), view z negative ahead)
// and whether a fade can bite a bounding sphere this frame.

#include <cmath>

#include "gfx3d/fades.hpp"
#include "test.hpp"

namespace {
float factor(const float pair[2], float depth) {
    const float f = -depth * pair[0] + pair[1];
    return f < 0 ? 0 : (f > 1 ? 1 : f);
}
bool near(float a, float b) { return std::fabs(a - b) < 1e-5f; }
} // namespace

NNH_TEST(near_pair_zero_at_near_one_at_end) {
    float p[2];
    nnh::detail::near_fade_pair(0.5f, 2.0f, p);
    CHECK(near(factor(p, 0.5f), 0) && near(factor(p, 2.5f), 1) && near(factor(p, 1.5f), 0.5f));
    CHECK(factor(p, 40) == 1 && factor(p, 0.1f) == 0);
}

NNH_TEST(far_pair_one_at_start_zero_at_end) {
    float p[2];
    nnh::detail::far_fade_pair(10, 30, p);
    CHECK(near(factor(p, 10), 1) && near(factor(p, 30), 0) && near(factor(p, 20), 0.5f));
    CHECK(factor(p, 2) == 1 && factor(p, 80) == 0);
}

NNH_TEST(off_pair_is_0_1) {
    nnh::detail::DrawRecord r{};
    float f[4] = {9, 9, 9, 9};
    CHECK(!nnh::detail::record_fades(r, 0.1f, 5, 1, f));
    CHECK(f[0] == 0 && f[1] == 1 && f[2] == 0 && f[3] == 1);
}

NNH_TEST(bite_near_when_sphere_reaches_range) {
    CHECK(nnh::detail::near_fade_bites(0.1f, 2.0f, 3.0f, 1.0f));  // nearest point at 2 < 2.1
    CHECK(nnh::detail::far_fade_bites(10, 30, 8.0f, 2.5f));       // farthest point at 10.5 > 10
    nnh::detail::DrawRecord r{};
    r.near_fade = 2;
    float f[4];
    CHECK(nnh::detail::record_fades(r, 0.1f, 3.0f, 1.0f, f));
    CHECK(f[2] == 0 && f[3] == 1 && f[0] != 0); // only the near pair is on
}

// Spec 041 (T3.1): the comfort pair (alpha 0 at the cut, 1 at `full`) replaces a near fade that ends nearer.
NNH_TEST(comfort_pair_replaces_nearer_near_fade) {
    const nnh::detail::ComfortPair comfort{2.8f, 3.3f};
    nnh::detail::DrawRecord r{};
    float f[4];
    CHECK(nnh::detail::record_fades(r, 0.1f, 3.0f, 0.5f, f, comfort)); // no fade of its own: the comfort one
    CHECK(near(factor(f, 2.8f), 0) && near(factor(f, 3.3f), 1) && factor(f, 3.05f) > 0.4f && factor(f, 3.05f) < 0.6f);
    r.near_fade = 0.5f; // ends at 0.6, nearer than 3.3: replaced
    CHECK(nnh::detail::record_fades(r, 0.1f, 3.0f, 0.5f, f, comfort) && near(factor(f, 2.8f), 0));
    r.near_fade = 2.9f; // ends at 3.0: past the cut but nearer than `full`: still the comfort one (review M7)
    CHECK(nnh::detail::record_fades(r, 0.1f, 3.0f, 0.5f, f, comfort) && near(factor(f, 2.8f), 0) &&
          near(factor(f, 3.3f), 1));
    r.near_fade = 5.0f; // ends at 5.1, farther: its own
    CHECK(nnh::detail::record_fades(r, 0.1f, 3.0f, 0.5f, f, comfort) && near(factor(f, 0.1f), 0) &&
          near(factor(f, 5.1f), 1));
}

NNH_TEST(comfort_pair_bites_only_near_the_cut) {
    const nnh::detail::ComfortPair comfort{2.8f, 3.3f};
    nnh::detail::DrawRecord r{};
    float f[4] = {9, 9, 9, 9};
    CHECK(!nnh::detail::record_fades(r, 0.1f, 4.0f, 0.5f, f, comfort)); // nearest point 3.5 > 3.3
    CHECK(f[0] == 0 && f[1] == 1 && f[2] == 0 && f[3] == 1);
    const nnh::detail::ComfortPair cut_only{2.8f, 2.8f}; // comfort_fade 0: the cut alone, no blending
    CHECK(!nnh::detail::record_fades(r, 0.1f, 3.0f, 0.5f, f, cut_only));
}

NNH_TEST(no_bite_when_sphere_beyond) {
    CHECK(!nnh::detail::near_fade_bites(0.1f, 2.0f, 3.2f, 1.0f)); // nearest point at 2.2
    CHECK(!nnh::detail::far_fade_bites(10, 30, 8.0f, 1.5f));      // farthest point at 9.5
    nnh::detail::DrawRecord r{};
    r.near_fade = 2, r.fade_start = 10, r.fade_end = 30;
    float f[4];
    CHECK(!nnh::detail::record_fades(r, 0.1f, 5.0f, 1.0f, f));
    CHECK(f[0] == 0 && f[1] == 1 && f[2] == 0 && f[3] == 1);
}
