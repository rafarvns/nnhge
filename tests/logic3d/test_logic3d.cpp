// The 3D forms of approach and smooth, and the checksum feeds (spec 037 FR-5, FR-6, FR-7; T5.1).

#include "nnh/logic3d.hpp"
#include "test.hpp"

#include <cmath>

using nnh::Checksum;
using nnh::Quat;
using nnh::Vec3;

NNH_TEST(smooth_vec3_lands) {
    Vec3 p{0.65f, -120.0f, 3.0f};
    const Vec3 target{0.0f, 40.0f, 3.0f};
    int landed_at = -1;
    for (int frame = 1; frame <= 1000; ++frame) {
        p = nnh::smooth(p, target, 0.2f);
        CHECK(std::fpclassify(p.x) != FP_SUBNORMAL && std::fpclassify(p.y) != FP_SUBNORMAL &&
              std::fpclassify(p.z) != FP_SUBNORMAL);
        if (p == target && landed_at < 0) landed_at = frame;
        if (landed_at >= 0) CHECK(p == target);
    }
    CHECK(p == target);
    CHECK(landed_at > 60 && landed_at < 120);
    const Vec3 once = nnh::smooth(Vec3{0, 0, 0}, Vec3{10, -20, 4}, 0.5f);
    CHECK(once == (Vec3{5, -10, 2}));
}

NNH_TEST(approach_vec3_never_passes) {
    const Vec3 p = nnh::approach(Vec3{0, 0, 0}, Vec3{20, 30, 60}, 7.0f); // 2-3-6-7: exact
    CHECK(p == (Vec3{2, 3, 6}));
    Vec3 q{-7.3f, 12.9f, 4.0f};
    const Vec3 target{101.7f, -55.1f, -20.5f};
    int frames = 0;
    while (!(q == target) && frames < 1000) {
        const float before = nnh::length(target - q);
        q = nnh::approach(q, target, 1.3f);
        CHECK(nnh::length(target - q) < before);
        ++frames;
    }
    CHECK(q == target);
    CHECK(frames == 101); // 130.8 units at 1.3 per frame
    CHECK(nnh::approach(target, target, 1.0f) == target);
    CHECK(nnh::approach(Vec3{1, 2, 3}, target, 0.0f) == (Vec3{1, 2, 3}));
}

NNH_TEST(checksum_feeds_vec3_and_quat) {
    Checksum vec, vec_parts, quat, quat_parts;
    vec.add(Vec3{1.5f, -2.0f, 0.25f});
    vec_parts.add(1.5f).add(-2.0f).add(0.25f);
    CHECK(vec.value() == vec_parts.value());
    quat.add(Quat{0.1f, 0.2f, 0.3f, 0.9f});
    quat_parts.add(0.1f).add(0.2f).add(0.3f).add(0.9f);
    CHECK(quat.value() == quat_parts.value());
    static_assert((Checksum{}.add(Vec3{1, 2, 3}).value()) == (Checksum{}.add(1.0f).add(2.0f).add(3.0f).value()));
}
