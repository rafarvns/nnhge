// blend for Color and Transform2D (spec 037 FR-11; T4.4): channels rounded to nearest, a rotation the short way.

#include "nnh/gfx.hpp"
#include "nnh/step_clock.hpp"
#include "nnh/transform.hpp"
#include "test.hpp"

#include <cmath>

using nnh::Color;
using nnh::Transform2D;

NNH_TEST(blend_color_rounds) {
    const Color a{0, 10, 255, 255};
    const Color b{255, 11, 0, 55};
    const Color start = nnh::blend(a, b, 0.0f);
    CHECK(start.r == 0 && start.g == 10 && start.b == 255 && start.a == 255);
    const Color half = nnh::blend(a, b, 0.5f);
    CHECK(half.r == 128); // 127.5 rounds to nearest (up)
    CHECK(half.g == 11);  // 10.5
    CHECK(half.b == 128);
    CHECK(half.a == 155);
    const Color quarter = nnh::blend(a, b, 0.25f);
    CHECK(quarter.r == 64); // 63.75
    CHECK(quarter.g == 10); // 10.25
    CHECK(quarter.b == 191);
    CHECK(quarter.a == 205);
    const Color end = nnh::blend(a, b, 1.0f);
    CHECK(end.r == 255 && end.g == 11 && end.b == 0 && end.a == 55);
    const Color clamped = nnh::blend(a, b, 2.0f); // an alpha outside 0..1 never wraps a channel
    CHECK(clamped.r == 255 && clamped.b == 0);
}

NNH_TEST(blend_transform2d_rotation_short_way) {
    Transform2D a, b;
    a.position = {0, 0};
    a.rotation = 3.0f; // just below +pi
    a.scale = {1, 1};
    b.position = {10, -20};
    b.rotation = -3.0f; // just above -pi: 0.283 rad further the short way
    b.scale = {3, 0.5f};
    const Transform2D half = nnh::blend(a, b, 0.5f);
    CHECK(half.position.x == 5.0f && half.position.y == -10.0f);
    CHECK(half.scale.x == 2.0f && half.scale.y == 0.75f);
    CHECK(std::fabs(half.rotation - (3.0f + 0.14159f)) < 1e-4f); // through pi, not back through 0
    const Transform2D start = nnh::blend(a, b, 0.0f);
    CHECK(start.rotation == 3.0f && start.position.x == 0.0f && start.scale.x == 1.0f);
    nnh::Stepped<Transform2D> pair;
    pair.set(a);
    pair.step(b);
    CHECK(pair.at(0.5f).position.x == 5.0f);
}
