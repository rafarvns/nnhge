// alpha, blend and Stepped<T> (spec 037 FR-11; T4.3): the accumulated part of a step is in [0, 1); a blended value
// lies between its two steps; the pair value keeps the last two.

#include "nnh/step_clock.hpp"
#include "test.hpp"

using nnh::StepClock;
using nnh::Stepped;
using nnh::Vec2;

namespace game {
struct Health { // a game's own type with its own blend, found in its namespace
    int value = 0;
};
constexpr Health blend(Health previous, Health current, float alpha) {
    return {previous.value + static_cast<int>(static_cast<float>(current.value - previous.value) * alpha)};
}
} // namespace game

static_assert(nnh::blend(2.0f, 4.0f, 0.5f) == 3.0f);

NNH_TEST(alpha_in_unit_range) {
    const int rates[][2] = {{3, 10}, {1, 3}, {7, 8}, {65534, 65535}, {1, 65535}, {5, 2}, {0, 1}, {1, 1}};
    for (const auto& rate : rates) {
        StepClock clock{rate[0], rate[1]};
        for (int frame = 0; frame < 1000; ++frame) {
            (void)clock.advance();
            const float a = clock.alpha();
            CHECK(a >= 0.0f && a < 1.0f);
        }
    }
    StepClock c{3, 10};
    CHECK(c.alpha() == 0.0f);
    (void)c.advance();
    CHECK(c.alpha() == 3.0f / 10.0f);
    (void)c.advance();
    (void)c.advance();
    CHECK(c.alpha() == 9.0f / 10.0f);
    (void)c.advance(); // the step: 12/10 -> 2/10 left
    CHECK(c.alpha() == 2.0f / 10.0f);
}

NNH_TEST(blend_lies_between) {
    CHECK(nnh::blend(10.0f, 20.0f, 0.0f) == 10.0f);
    CHECK(nnh::blend(10.0f, 20.0f, 0.25f) == 12.5f);
    CHECK(nnh::blend(20.0f, 10.0f, 0.25f) == 17.5f);
    for (int i = 0; i < 100; ++i) {
        const float alpha = static_cast<float>(i) / 100.0f;
        const float v = nnh::blend(-3.0f, 9.0f, alpha);
        CHECK(v >= -3.0f && v <= 9.0f);
        const Vec2 p = nnh::blend(Vec2{0, 100}, Vec2{50, -100}, alpha);
        CHECK(p.x >= 0 && p.x <= 50 && p.y <= 100 && p.y >= -100);
    }
    const Vec2 half = nnh::blend(Vec2{0, 100}, Vec2{50, -100}, 0.5f);
    CHECK(half.x == 25.0f && half.y == 0.0f);
}

NNH_TEST(stepped_set_and_step) {
    Stepped<float> x;
    CHECK(x.previous == 0.0f && x.current == 0.0f);
    x.set(5.0f); // a teleport: both
    CHECK(x.previous == 5.0f && x.current == 5.0f);
    CHECK(x.at(0.5f) == 5.0f);
    x.step(9.0f);
    CHECK(x.previous == 5.0f && x.current == 9.0f);
    CHECK(x.at(0.0f) == 5.0f);
    CHECK(x.at(0.5f) == 7.0f);
    x.step(10.0f);
    CHECK(x.previous == 9.0f && x.current == 10.0f);
    Stepped<Vec2> p;
    p.set({1, 1});
    p.step({3, 5});
    CHECK(p.at(0.5f) == (Vec2{2, 3}));
    Stepped<game::Health> hp; // found by argument-dependent lookup
    hp.set({100});
    hp.step({50});
    CHECK(hp.at(0.5f).value == 75);
    static_assert(sizeof(Stepped<Vec2>) == 2 * sizeof(Vec2));
}
