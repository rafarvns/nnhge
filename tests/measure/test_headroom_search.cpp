// The headroom probe's search (src/measure/headroom_search.hpp, spec 038 T4.2, FR-4, AC-3), driven by a simulated frame:
// a fixed cost plus the load, holding while it fits one display slot.

#include "measure/headroom_search.hpp"
#include "test.hpp"

using nnh::detail::HeadroomSearch;
using nnh::profile::HeadroomState;

namespace {

constexpr std::int64_t kSlot = 16'714'000;
constexpr std::int64_t kGrid = 250'000;

/// Runs a search to its end against a frame of `cost` ns plus the load; `flaky(window)` may turn a held window into a
/// lost one, `overshoot(window)` reports a load that overshot.
template <typename Flaky, typename Over>
HeadroomSearch run(std::int64_t cost, int confirmations, Flaky flaky, Over overshoot) {
    HeadroomSearch s;
    s.start(static_cast<int>(16'000'000 / kGrid), confirmations);
    for (int guard = 0; s.running() && guard < 200; ++guard) {
        const int w = s.windows();
        const bool held = cost + s.step() * kGrid <= kSlot && !flaky(w);
        s.trial(held, overshoot(w));
    }
    return s;
}

HeadroomSearch run(std::int64_t cost, int confirmations = 2) {
    return run(cost, confirmations, [](int) { return false; }, [](int) { return false; });
}

} // namespace

NNH_TEST(headroom_finds_headroom_within_one_step) {
    const HeadroomSearch s = run(10'000'000); // 6.714 ms of headroom
    CHECK(s.state() == HeadroomState::Done);
    CHECK(!s.losing());
    const std::int64_t found = s.best() * kGrid;
    CHECK(found <= kSlot - 10'000'000);
    CHECK(kSlot - 10'000'000 - found < kGrid);
    CHECK(s.best() == 26); // 6.50 ms
    const HeadroomSearch empty = run(3'700'000); // an empty frame: 13.01 ms
    CHECK(empty.best() == 52);
}

NNH_TEST(headroom_confirmations_counted) {
    const HeadroomSearch s = run(10'000'000, 3);
    CHECK(s.state() == HeadroomState::Done);
    CHECK(s.confirmations() == 3);
    const HeadroomSearch none = run(10'000'000, 0);
    CHECK(none.state() == HeadroomState::Done);
    CHECK(none.confirmations() == 0);
    CHECK(none.windows() == s.windows() - 3);
}

NNH_TEST(headroom_step_down_on_failed_confirm) {
    // The first confirmation window fails (a hiccup at the edge): one step down, then confirmed there.
    int first_confirm = -1;
    HeadroomSearch probe = run(10'000'000, 2);
    first_confirm = probe.windows() - 2; // the index of the first confirmation window
    const HeadroomSearch s = run(10'000'000, 2, [&](int w) { return w == first_confirm; }, [](int) { return false; });
    CHECK(s.state() == HeadroomState::Done);
    CHECK(s.best() == 25);
    CHECK(s.confirmations() == 2);
    CHECK(s.windows() == probe.windows() + 1);
}

NNH_TEST(headroom_drifting_clock_inconclusive) {
    // A load that overshoots its ask by more than a step: the clock is the limit.
    const HeadroomSearch s = run(10'000'000, 2, [](int) { return false; }, [](int w) { return w == 3; });
    CHECK(s.state() == HeadroomState::Inconclusive);
    CHECK(s.windows() == 4);
    // A frame whose confirmations keep failing: more than two step-downs.
    int confirm_from = run(10'000'000, 2).windows() - 2;
    const HeadroomSearch d = run(10'000'000, 2, [&](int w) { return w >= confirm_from; }, [](int) { return false; });
    CHECK(d.state() == HeadroomState::Inconclusive);
}

NNH_TEST(headroom_third_step_down_is_inconclusive) {
    // Two step-downs are allowed; the third failed confirmation ends the search, even if the next step would hold.
    const int c0 = run(10'000'000, 1).windows() - 1; // the first confirmation window
    const HeadroomSearch s =
        run(10'000'000, 1, [&](int w) { return w >= c0 && w <= c0 + 2; }, [](int) { return false; });
    CHECK(s.state() == HeadroomState::Inconclusive);
    CHECK(s.windows() == c0 + 3);
    const HeadroomSearch two =
        run(10'000'000, 1, [&](int w) { return w >= c0 && w <= c0 + 1; }, [](int) { return false; });
    CHECK(two.state() == HeadroomState::Done); // two step-downs, then confirmed
    CHECK(two.best() == 24);
}

NNH_TEST(headroom_losing_baseline_none) {
    const HeadroomSearch s = run(20'000'000); // over a slot without any load
    CHECK(s.state() == HeadroomState::Done);
    CHECK(s.losing());
    CHECK(s.best() == 0);
    CHECK(s.windows() == 2); // the baseline retried once
    // One lost baseline window is retried.
    const HeadroomSearch r = run(10'000'000, 2, [](int w) { return w == 0; }, [](int) { return false; });
    CHECK(r.state() == HeadroomState::Done);
    CHECK(!r.losing());
    CHECK(r.best() == 26);
}

NNH_TEST(headroom_window_count_under_budget) {
    const HeadroomSearch s = run(10'000'000);
    CHECK(s.windows() <= 10); // 1 baseline + 7 search + 2 confirmations: 700 frames of 70 at the defaults ≈ 12 s
    HeadroomSearch idle;
    CHECK(idle.state() == HeadroomState::Idle);
    idle.trial(true, false); // not running: ignored
    CHECK(idle.windows() == 0);
}
