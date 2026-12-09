// approach and smooth for Vec2 (spec 037 FR-5, FR-6; T3.2): smooth per coordinate, approach along the line.

#include "nnh/smooth.hpp"
#include "test.hpp"

#include <cmath>

using nnh::Vec2;

NNH_TEST(smooth_vec2_lands_each_coordinate) {
    Vec2 p{0.65f, -120.0f};
    const Vec2 target{0.0f, 40.0f};
    int x_landed = -1, y_landed = -1;
    for (int frame = 1; frame <= 1000; ++frame) {
        p = nnh::smooth(p, target, 0.2f);
        CHECK(std::fpclassify(p.x) != FP_SUBNORMAL && std::fpclassify(p.y) != FP_SUBNORMAL);
        if (p.x == target.x && x_landed < 0) x_landed = frame;
        if (p.y == target.y && y_landed < 0) y_landed = frame;
    }
    CHECK(p == target);
    CHECK(x_landed == 60);
    CHECK(y_landed > 60 && y_landed < 120); // each coordinate on its own
    const Vec2 once = nnh::smooth(Vec2{0, 0}, Vec2{10, -20}, 0.5f);
    CHECK(once.x == nnh::smooth(0.0f, 10.0f, 0.5f) && once.y == nnh::smooth(0.0f, -20.0f, 0.5f));
}

NNH_TEST(approach_vec2_step_length) {
    const Vec2 p = nnh::approach(Vec2{0, 0}, Vec2{30, 40}, 5.0f); // a 3-4-5 triangle: exact
    CHECK(p.x == 3.0f && p.y == 4.0f);
    const Vec2 q = nnh::approach(Vec2{10, 10}, Vec2{10, -90}, 25.0f);
    CHECK(q.x == 10.0f && q.y == -15.0f);
    CHECK(nnh::approach(Vec2{1, 2}, Vec2{5, 6}, 0.0f) == (Vec2{1, 2}));
}

NNH_TEST(approach_vec2_lands_exactly) {
    Vec2 p{-7.3f, 12.9f};
    const Vec2 target{101.7f, -55.1f};
    int frames = 0;
    while (!(p == target) && frames < 1000) {
        const float before = (target.x - p.x) * (target.x - p.x) + (target.y - p.y) * (target.y - p.y);
        p = nnh::approach(p, target, 1.3f);
        const float after = (target.x - p.x) * (target.x - p.x) + (target.y - p.y) * (target.y - p.y);
        CHECK(after < before); // always closer
        ++frames;
    }
    CHECK(p == target);
    CHECK(frames == 99); // 128.5 px at 1.3 per frame: 98 full steps and the rest
    CHECK(nnh::approach(target, target, 2.0f) == target);
    CHECK(nnh::approach(Vec2{0, 0}, Vec2{1, 1}, 2.0f) == (Vec2{1, 1})); // within a step
}
