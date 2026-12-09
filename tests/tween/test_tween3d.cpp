// Vec3 and Quat tweens (spec 042 FR-12; T4.1, T4.2, AC-7): golden values on fixed frames, loops and yoyo, setters and
// sequences, a scene-bound set, the short way for more than half a turn, `by` as a rotation, unit results.

#include <cmath>

#include "nnh/math3d.hpp"
#include "nnh/scene.hpp"
#include "tween/tween_internal.hpp"
#include "tween_fixture.hpp"

using nnh::Frames;
using nnh::LoopMode;
using nnh::Quat;
using nnh::TweenSet;
using nnh::Vec3;
using tween_test::run;

namespace {

float norm(Quat q) { return std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); }
// The angle between two rotations (0..π), whatever the sign of either quaternion.
float angle_between(Quat a, Quat b) {
    float d = std::fabs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w) / (norm(a) * norm(b));
    d = d > 1.0f ? 1.0f : d;
    return 2.0f * std::acos(d);
}

} // namespace

NNH_TEST(tween_vec3_goldens) {
    float out[4] = {};
    const Vec3 v{1, -2, 3};
    nnh::detail::tween_pack(nnh::detail::TweenKind::Vec3, &v, out);
    CHECK(out[0] == 1 && out[1] == -2 && out[2] == 3);
    CHECK(nnh::detail::tween_components(nnh::detail::TweenKind::Vec3) == 3);
    CHECK(nnh::detail::tween_components(nnh::detail::TweenKind::Quat) == 4);
    TweenSet set({.tweens = 4});
    Vec3 p{0, 10, -20};
    set.to(&p, Vec3{60, -50, 40}, Frames{60});
    run(set, 1);
    CHECK(p == (Vec3{1, 9, -19}));
    run(set, 29);
    CHECK(p == (Vec3{30, -20, 10}));
    run(set, 30);
    CHECK(p == (Vec3{60, -50, 40}));
    CHECK(!set.active());
    // An easing per component, the same bits as three float tweens.
    Vec3 q{};
    float x = 0, y = 0, z = 0;
    set.to(&q, Vec3{7, 11, 13}, Frames{17}, {.ease = nnh::Ease::CubicOut});
    set.to(&x, 7.0f, Frames{17}, {.ease = nnh::Ease::CubicOut});
    set.to(&y, 11.0f, Frames{17}, {.ease = nnh::Ease::CubicOut});
    set.to(&z, 13.0f, Frames{17}, {.ease = nnh::Ease::CubicOut});
    for (int i = 0; i < 17; ++i) {
        set.update();
        CHECK(q.x == x && q.y == y && q.z == z);
    }
}

NNH_TEST(tween_vec3_loops_and_yoyo) {
    TweenSet set({.tweens = 4});
    Vec3 p{};
    set.to(&p, Vec3{10, 20, 30}, Frames{10}, {.loops = 2, .loop_mode = LoopMode::Yoyo});
    run(set, 10);
    CHECK(p == (Vec3{10, 20, 30}));
    run(set, 5);
    CHECK(p == (Vec3{5, 10, 15}));
    run(set, 5);
    CHECK(p == Vec3{});
    CHECK(!set.active());
    set.by(&p, Vec3{1, 1, 1}, Frames{2}, {.loops = 3});
    run(set, 6);
    CHECK(p == (Vec3{1, 1, 1})); // Restart loops of `by` replay the same delta from the captured start
}

NNH_TEST(tween_vec3_setter_and_sequence) {
    TweenSet set({.tweens = 8, .steps = 4});
    Vec3 seen{};
    int calls = 0;
    set.from_to(nnh::Setter<Vec3>{[&seen, &calls](Vec3 v) {
                    seen = v;
                    ++calls;
                }},
                Vec3{0, 0, 0}, Vec3{4, 8, 12}, Frames{4});
    run(set, 2);
    CHECK(seen == (Vec3{2, 4, 6}) && calls >= 2);
    Vec3 a{}, b{};
    set.sequence().to(&a, Vec3{2, 2, 2}, Frames{2}).to(&b, Vec3{-2, -2, -2}, Frames{2});
    run(set, 2);
    CHECK(a == (Vec3{2, 2, 2}) && b == Vec3{});
    run(set, 2);
    CHECK(b == (Vec3{-2, -2, -2}));
}

NNH_TEST(tween_quat_goldens) {
    TweenSet set({.tweens = 4});
    Quat q{};
    const Quat end = nnh::quat_axis_angle({0, 1, 0}, 1.0f);
    set.to(&q, end, Frames{30});
    float last_angle = 0.0f;
    for (int i = 1; i <= 30; ++i) {
        set.update();
        const float a = angle_between(Quat{}, q);
        CHECK(a >= last_angle - 1e-6f); // turning one way
        last_angle = a;
        CHECK(std::fabs(norm(q) - 1.0f) < 1e-6f);
        CHECK(q.x == 0.0f && q.z == 0.0f); // about +y only
    }
    CHECK(q == nnh::normalize(end) || angle_between(q, end) < 1e-6f);
    // Halfway: the normalised linear blend of the two (an nlerp at t = 0.5).
    Quat h{};
    set.to(&h, end, Frames{2});
    run(set, 1);
    const Quat mid = nnh::nlerp(Quat{}, end, 0.5f);
    CHECK(angle_between(h, mid) < 1e-5f);
}

NNH_TEST(tween_quat_goes_the_short_way) {
    TweenSet set({.tweens = 4});
    // From +170° to −170° about z: 20° the short way, not 340°.
    Quat q = nnh::quat_axis_angle({0, 0, 1}, 170.0f * 3.14159265f / 180.0f);
    const Quat end = nnh::quat_axis_angle({0, 0, 1}, -170.0f * 3.14159265f / 180.0f);
    const Quat start = q;
    set.to(&q, end, Frames{20});
    float most = 0.0f;
    for (int i = 0; i < 20; ++i) {
        set.update();
        const float a = angle_between(start, q);
        most = a > most ? a : most;
    }
    CHECK(most < 21.0f * 3.14159265f / 180.0f);
    CHECK(angle_between(q, end) < 1e-5f);
}

NNH_TEST(tween_quat_by) {
    TweenSet set({.tweens = 4});
    Quat q = nnh::quat_axis_angle({0, 1, 0}, 0.5f);
    const Quat delta = nnh::quat_axis_angle({1, 0, 0}, 0.75f);
    const Quat expected = delta * q;
    set.by(&q, delta, Frames{10});
    run(set, 10);
    CHECK(angle_between(q, expected) < 1e-5f);
}

NNH_TEST(tween_quat_yoyo_and_scene_binding) {
    tween_test::restart();
    struct Turret : nnh::Scene {
        void on_enter() override {
            tweens.to(&rotation, nnh::quat_axis_angle({0, 1, 0}, 2.0f), Frames{8},
                      {.loops = 2, .loop_mode = LoopMode::Yoyo});
        }
        TweenSet tweens{*this, {.tweens = 4}};
        Quat rotation{};
    };
    {
        Turret scene;
        nnh::scenes::push(scene);
        // Updated by the scene: out to the end in 8 updates, then back in 8 (the yoyo); then idle.
        float closest_to_end = 10.0f;
        for (int i = 0; i < 20; ++i) {
            CHECK(nnh::frame());
            nnh::scenes::update_and_draw();
            const float a = angle_between(scene.rotation, nnh::quat_axis_angle({0, 1, 0}, 2.0f));
            closest_to_end = a < closest_to_end ? a : closest_to_end;
        }
        CHECK(closest_to_end < 1e-5f);
        CHECK(angle_between(scene.rotation, Quat{}) < 1e-5f);
        CHECK(!scene.tweens.active());
        nnh::scenes::pop();
        CHECK(nnh::frame());
        nnh::scenes::update_and_draw();
    }
    nnh::shutdown();
}

NNH_TEST(tween_quat_result_is_unit) {
    TweenSet set({.tweens = 4});
    Quat q{0, 0, 0, 2}; // not unit: written values are
    set.to(&q, Quat{0, 3, 0, 0}, Frames{7}, {.ease = nnh::Ease::BackOut}); // overshoot too
    for (int i = 0; i < 7; ++i) {
        set.update();
        CHECK(std::fabs(norm(q) - 1.0f) < 1e-6f);
    }
    CHECK(q == (Quat{0, 1, 0, 0}));
    Quat seen{};
    set.from_to(nnh::Setter<Quat>{[&seen](Quat v) { seen = v; }}, Quat{}, nnh::quat_axis_angle({1, 0, 0}, 3.0f),
                Frames{3});
    run(set, 3);
    CHECK(std::fabs(norm(seen) - 1.0f) < 1e-6f);
}
