// StepClock (spec 037 FR-9, FR-10, FR-12; T4.1, T4.2): whole-fraction rates, the cap, rate changes, hit-stop,
// independent clocks, and compile-time evaluation.

#include "crash/crash_internal.hpp"
#include "nnh/build.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/step_clock.hpp"
#include "test.hpp"

#include <type_traits>

using nnh::StepClock;

static_assert(sizeof(StepClock) == 16);
static_assert(std::is_trivially_copyable_v<StepClock>);

namespace {

constexpr int steps_in(int numerator, int denominator, int frames) {
    StepClock clock{numerator, denominator};
    int total = 0;
    for (int i = 0; i < frames; ++i) total += clock.advance();
    return total;
}
static_assert(steps_in(3, 10, 100) == 30); // compile time agrees with the run-time tests below
static_assert(steps_in(1, 1, 60) == 60);
static_assert(steps_in(0, 1, 60) == 0);

bool crashes(void (*fn)()) {
    nnh::detail::crash_install();
    return nnh::platform_fake::run_expecting_crash(fn);
}

StepClock g_made;
void make_with_denominator_0() { g_made = StepClock{1, 0}; }
void set_rate_with_denominator_0() { g_made.set_rate(3, 0); }

} // namespace

NNH_TEST(step_clock_3_10_pattern) {
    StepClock clock{3, 10};
    const int expected[] = {4, 7, 10, 14, 17, 20, 24, 27, 30, 34}; // the documented frames
    int next = 0, total = 0;
    for (int frame = 1; frame <= 100; ++frame) {
        const int steps = clock.advance();
        CHECK(steps == 0 || steps == 1);
        if (steps == 1 && next < 10) CHECK(frame == expected[next++]);
        total += steps;
    }
    CHECK(next == 10);
    CHECK(total == 30);
    CHECK(clock.numerator() == 3 && clock.denominator() == 10);
}

NNH_TEST(step_clock_rate_0_and_2) {
    StepClock frozen{0};
    StepClock twice{2};
    StepClock one; // the default: one step per frame
    int f = 0, t = 0, o = 0;
    for (int frame = 0; frame < 100; ++frame) {
        f += frozen.advance();
        const int steps = twice.advance();
        CHECK(steps == 2);
        t += steps;
        o += one.advance();
    }
    CHECK(f == 0);
    CHECK(t == 200);
    CHECK(o == 100);
    StepClock three_halves{3, 2}; // 1, 2, 1, 2, ...
    CHECK(three_halves.advance() == 1);
    CHECK(three_halves.advance() == 2);
    CHECK(three_halves.advance() == 1);
}

NNH_TEST(step_clock_cap_at_rate_100) {
    StepClock fast{100};
    for (int frame = 0; frame < 10; ++frame) CHECK(fast.advance() == 4); // the cap, not 100
    CHECK(fast.alpha() == 0.0f);                                        // the dropped steps are not kept
    StepClock capped{100, 1, 8};
    CHECK(capped.advance() == 8);
    CHECK(capped.max_steps() == 8);
    StepClock at_least_one{5, 1, 0}; // a cap below 1 counts as 1
    CHECK(at_least_one.advance() == 1);
}

NNH_TEST(step_clock_bad_denominator) {
    CHECK(crashes(make_with_denominator_0) == nnh::build::kAssertsEnabled);
    CHECK(crashes(set_rate_with_denominator_0) == nnh::build::kAssertsEnabled);
    if constexpr (!nnh::build::kAssertsEnabled) { // Release: counts as 1
        CHECK(g_made.denominator() == 1);
        CHECK(g_made.numerator() == 3);
    }
}

NNH_TEST(step_clock_rate_change_shows_next_frame) {
    StepClock clock{1};
    int answers[13] = {};
    for (int frame = 1; frame <= 12; ++frame) {
        answers[frame] = clock.advance();
        if (frame == 10) clock.set_rate(0); // during frame 10, after its advance()
    }
    CHECK(answers[10] == 1); // frame 10 keeps the old rate
    CHECK(answers[11] == 0); // frame 11 is the first with the new one
    CHECK(answers[12] == 0);
    // The accumulated part is kept across a change of denominator: 2/3 of a step stays 2/3 (rounded down).
    StepClock third{1, 3};
    CHECK(third.advance() == 0);
    CHECK(third.advance() == 0); // 2/3 accumulated
    third.set_rate(1, 6);        // -> 4/6
    CHECK(third.alpha() == 4.0f / 6.0f);
    CHECK(third.advance() == 0); // 5/6
    CHECK(third.advance() == 1); // 6/6
}

NNH_TEST(step_clock_hold_delays_by_12) {
    StepClock plain{3, 10}, held{3, 10};
    int plain_frames[40], held_frames[40];
    int p = 0, h = 0;
    for (int frame = 1; frame <= 120; ++frame) {
        if (frame == 6) held.hold(12); // during frame 5's update, seen from frame 6 on
        if (plain.advance() == 1 && p < 40) plain_frames[p++] = frame;
        if (held.advance() == 1 && h < 40) held_frames[h++] = frame;
    }
    CHECK(p >= 30 && h >= 30);
    CHECK(held_frames[0] == plain_frames[0]); // frame 4: before the hold
    for (int i = 1; i < 30; ++i) CHECK(held_frames[i] == plain_frames[i] + 12);
    StepClock c{1, 2};
    CHECK(c.advance() == 0); // half a step
    c.hold(3);
    CHECK(c.held() == 3);
    const float alpha = c.alpha();
    CHECK(c.advance() == 0);
    CHECK(c.alpha() == alpha); // the remainder stands while held
    CHECK(c.advance() == 0);
    CHECK(c.advance() == 0);
    CHECK(c.held() == 0);
    CHECK(c.advance() == 1); // and is used afterwards
}

NNH_TEST(step_clock_hold_during_hold) {
    StepClock c;
    c.hold(10);
    CHECK(c.advance() == 0);
    c.hold(3); // shorter than what is left (9): ignored
    CHECK(c.held() == 9);
    c.hold(20); // longer: kept
    CHECK(c.held() == 20);
    c.hold(-5); // nonsense: ignored
    c.hold(0);
    CHECK(c.held() == 20);
    int zeros = 0;
    while (c.advance() == 0) ++zeros;
    CHECK(zeros == 20);
}

NNH_TEST(step_clock_independent_clocks) {
    StepClock world{3, 10}, player, menu;
    world.hold(5);
    int w = 0, p = 0, m = 0;
    for (int frame = 0; frame < 100; ++frame) {
        w += world.advance();
        p += player.advance();
        if (frame % 2 == 0) m += menu.advance(); // a clock moves only when asked
    }
    CHECK(w == 28); // 95 frames at 3/10
    CHECK(p == 100);
    CHECK(m == 50);
    StepClock copy = world; // a copy continues identically (a save)
    for (int i = 0; i < 50; ++i) CHECK(copy.advance() == world.advance());
}
