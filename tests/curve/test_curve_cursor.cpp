// CurveCursor (spec 042 FR-6, FR-7; T2.3, AC-4): a three-stretch profile at golden distances on fixed frames, Stop,
// Loop and Bounce, "reached the end" on exactly one frame, moved on a 3/10 step clock's frames, the hint's bits, and a
// refused profile.

#include <cmath>

#include "crash/crash_internal.hpp"
#include "curve_fixtures.hpp"
#include "nnh/build.hpp"
#include "nnh/floats.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/step_clock.hpp"
#include "test.hpp"

namespace {

constexpr nnh::SpeedStretch kStretches[] = {{0, 20, 0}, {100, 5, 10}, {200, 30, 20}};
constexpr nnh::SpeedProfile kProfile{kStretches, 3};

// The rule of FR-6 written again on the test side (same float operations, -ffp-contract=off).
struct Model {
    float distance = 0, speed = 0;
    void step() {
        int active = -1;
        for (int i = 0; i < 3; ++i)
            if (kStretches[i].from <= distance) active = i;
        const float target = kStretches[active].speed, accel = kStretches[active].accel;
        if (accel > 0.0f) {
            const float a = accel / 60.0f, change = target - speed;
            speed = change > a ? speed + a : (change < -a ? speed - a : target);
        } else {
            speed = target;
        }
        distance = distance + speed / 60.0f;
    }
};

} // namespace

NNH_TEST(cursor_three_stretch_goldens) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    nnh::CurveCursor cur{0.0f};
    cur.set_profile(kProfile);
    Model m;
    for (int frame = 1; frame <= 1200; ++frame) {
        cur.advance(c);
        m.step();
        if (m.distance >= c.length()) break;
        CHECK(curve_test::same_bits(cur.distance(), m.distance));
        CHECK(curve_test::same_bits(cur.speed(), m.speed));
        if (frame == 60) CHECK(cur.distance() == m.distance && cur.stretch() == 0 && cur.speed() == 20.0f);
        if (frame == 600) CHECK(cur.stretch() == 1 && cur.speed() == 5.0f);
    }
    // Fixed frames, recorded: the speed eases down to 5 after 100 and up to 30 after 200.
    nnh::CurveCursor again{0.0f};
    again.set_profile(kProfile);
    for (int i = 0; i < 300; ++i) again.advance(c);
    CHECK(again.stretch() == 0 || again.stretch() == 1);
    CHECK(std::fabs(again.distance() - 100.0f) < 1.0f);
}

NNH_TEST(cursor_stop_loop_bounce) {
    const nnh::Curve3 c = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    const float l = c.length();
    const float speed = l * 60.0f / 100.5f; // a lap in 100.5 frames
    nnh::CurveCursor stop{speed, nnh::CurveEnd::Stop}, loop{speed, nnh::CurveEnd::Loop}, bounce{speed, nnh::CurveEnd::Bounce};
    for (int i = 0; i < 150; ++i) {
        stop.advance(c);
        loop.advance(c);
        bounce.advance(c);
    }
    CHECK(stop.distance() == l && stop.forward());
    CHECK(std::fabs(loop.distance() - (150.0f - 100.5f) * speed / 60.0f) < 1e-2f);
    CHECK(!bounce.forward());
    CHECK(std::fabs(bounce.distance() - (l - (150.0f - 100.5f) * speed / 60.0f)) < 1e-2f);
    for (int i = 0; i < 100; ++i) bounce.advance(c);
    CHECK(bounce.forward()); // back past the start: turned again
    // A negative speed runs backwards to the start.
    nnh::CurveCursor back{-speed, nnh::CurveEnd::Stop};
    back.set_distance(10.0f);
    for (int i = 0; i < 100; ++i) back.advance(c);
    CHECK(back.distance() == 0.0f);
}

NNH_TEST(cursor_reached_end_on_one_frame) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    for (int e = 0; e < 3; ++e) {
        nnh::CurveCursor cur{c.length() * 60.0f / 90.5f, static_cast<nnh::CurveEnd>(e)};
        int frames = 0, first = -1;
        for (int i = 1; i <= 150; ++i) {
            cur.advance(c);
            if (cur.reached_end()) {
                ++frames;
                if (first < 0) first = i;
            }
        }
        CHECK(first == 91);
        CHECK(frames == 1);
    }
}

NNH_TEST(cursor_by_hand_on_a_step_clock) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    nnh::CurveCursor ticked{0.0f}, direct{0.0f};
    ticked.set_profile(kProfile);
    direct.set_profile(kProfile);
    nnh::StepClock clock{3, 10};
    int steps = 0;
    for (int frame = 0; frame < 100; ++frame) {
        for (int n = clock.advance(); n > 0; --n, ++steps) ticked.advance(c);
    }
    CHECK(steps == 30);
    for (int i = 0; i < 30; ++i) direct.advance(c);
    CHECK(curve_test::same_bits(ticked.distance(), direct.distance()));
    CHECK(curve_test::same_bits(ticked.position(c), direct.position(c)));
}

NNH_TEST(cursor_hint_gives_the_same_bits) {
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    nnh::CurveCursor cur{37.0f, nnh::CurveEnd::Bounce};
    for (int i = 0; i < 2000; ++i) {
        cur.advance(c);
        CHECK(curve_test::same_bits(cur.position(c), c.position_at(cur.distance())));
        const nnh::CurveFrame a = cur.frame(c), b = c.frame_at(cur.distance());
        CHECK(curve_test::same_bits(a.up, b.up) && curve_test::same_bits(a.forward, b.forward));
    }
    nnh::CurveCursor jumped{5.0f};
    jumped.set_distance(250.0f); // by hand, far from the last hint
    jumped.advance(c);
    CHECK(curve_test::same_bits(jumped.position(c), c.position_at(jumped.distance())));
    // Under flush-to-zero: the same distances.
    nnh::CurveCursor plain{0.0f};
    plain.set_profile(kProfile);
    for (int i = 0; i < 900; ++i) plain.advance(c);
    const nnh::floats::FlushScope console;
    nnh::CurveCursor flushed{0.0f};
    flushed.set_profile(kProfile);
    for (int i = 0; i < 900; ++i) flushed.advance(c);
    CHECK(curve_test::same_bits(plain.distance(), flushed.distance()));
}

namespace {
nnh::CurveCursor g_refused{3.0f};
void set_descending() {
    static const nnh::SpeedStretch bad[] = {{0, 10, 0}, {50, 5, 0}, {40, 8, 0}};
    g_refused.set_profile({bad, 3});
}
void set_negative_accel() {
    static const nnh::SpeedStretch bad[] = {{0, 10, -1}};
    g_refused.set_profile({bad, 1});
}
bool asserts_or_is_ignored(void (*fn)()) {
    nnh::detail::crash_install();
    return nnh::platform_fake::run_expecting_crash(fn) == nnh::build::kAssertsEnabled;
}
} // namespace

NNH_TEST(cursor_rejects_a_descending_profile) {
    g_refused.set_profile(kProfile);
    CHECK(asserts_or_is_ignored(set_descending));
    CHECK(asserts_or_is_ignored(set_negative_accel));
    const nnh::Curve3 c = curve_test::make(curve_test::kUneven, curve_test::kUnevenCount);
    g_refused.advance(c); // the previous profile stayed
    CHECK(g_refused.stretch() == 0 && g_refused.speed() == 20.0f);
    g_refused.set_profile({});
    g_refused.advance(c);
    CHECK(g_refused.stretch() == -1 && g_refused.speed() == 3.0f);
}
