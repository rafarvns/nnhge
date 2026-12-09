// The cinematic mode (spec 036 FR-14 – FR-16, AC-6): the game reads idle controls while A and START reach the mode; a
// button held when it ends reads released until released; hold-to-skip publishes once at N frames; started and ended
// once each; advance reaches the queue; a button held at begin counts only after its release; two modes share one
// blocker; a bound mode is over on the frame its scene exits; the live panel's controls don't reach it.

#include "dialogue_fixture.hpp"
#include "input/input_block.hpp"
#include "nnh/input.hpp"
#include "nnh/scene.hpp"

using namespace dialogue_test;
using nnh::Button;
using nnh::Cinematic;

namespace {

constexpr std::uint32_t bit(Button b) { return static_cast<std::uint32_t>(b); }

struct Counts {
    int started = 0, ended = 0, skips = 0;
    nnh::Subscription a = nnh::events::subscribe<nnh::CinematicStarted>([this](const nnh::CinematicStarted&) { ++started; });
    nnh::Subscription b = nnh::events::subscribe<nnh::CinematicEnded>([this](const nnh::CinematicEnded&) { ++ended; });
    nnh::Subscription c =
        nnh::events::subscribe<nnh::CinematicSkipRequested>([this](const nnh::CinematicSkipRequested&) { ++skips; });
};

/// One frame with `held` buttons: the engine reads them, then the mode updates (as a scene would after input).
void step(Cinematic& c, std::uint32_t held) {
    fake::set_held_buttons(held);
    frame();
    c.update();
}

} // namespace

NNH_TEST(game_reads_idle_controls_reach_mode) {
    start();
    nnh::DialogueQueue q = make(simple());
    q.say({.text = "Hello there", .id = 1});
    Cinematic c;
    c.begin({.queue = &q});
    CHECK(c.active() && nnh::input::blocked());
    step(c, bit(Button::A));
    CHECK(!nnh::input::held(Button::A) && !nnh::input::pressed(Button::A));
    CHECK(q.fully_visible() && q.showing()); // the first advance: whole
    step(c, 0);
    step(c, bit(Button::A));
    CHECK(!q.showing()); // the second: ended
    step(c, bit(Button::Start));
    CHECK(c.skip_requested() && !nnh::input::held(Button::Start));
    c.clear_skip();
    CHECK(!c.skip_requested());
    c.end();
    step(c, 0);
    CHECK(!nnh::input::blocked());
}

NNH_TEST(held_at_end_reads_released_until_released) {
    start();
    Cinematic c;
    c.begin();
    step(c, bit(Button::B));
    c.end();
    step(c, bit(Button::B));
    CHECK(!nnh::input::held(Button::B)); // held through the end: filtered
    step(c, 0);
    step(c, bit(Button::B));
    CHECK(nnh::input::held(Button::B) && nnh::input::pressed(Button::B));
}

NNH_TEST(hold_skip_one_event_at_n_none_at_n_minus_1) {
    start();
    Counts counts;
    Cinematic c;
    c.begin({.skip_hold = 30});
    for (int i = 0; i < 29; ++i) step(c, bit(Button::Start));
    CHECK(!c.skip_requested() && c.skip_progress() > 0.95f && c.skip_progress() < 1.0f);
    step(c, 0);
    frame();
    CHECK(counts.skips == 0 && c.skip_progress() == 0.0f);
    for (int i = 0; i < 30; ++i) step(c, bit(Button::Start));
    CHECK(c.skip_requested() && c.skip_progress() == 1.0f);
    for (int i = 0; i < 10; ++i) step(c, bit(Button::Start));
    frame();
    CHECK(counts.skips == 1);
    c.end();
}

NNH_TEST(started_and_ended_once) {
    start();
    Counts counts;
    {
        Cinematic c;
        c.begin({.tag = 3});
        c.begin({.tag = 3}); // active: options only
        c.end();
        c.end();
        frame();
        CHECK(counts.started == 1 && counts.ended == 1);
        c.begin();
    } // destroyed while active: the block lifts, no event
    frame();
    CHECK(counts.started == 2 && counts.ended == 1 && !nnh::input::blocked());
}

NNH_TEST(advance_calls_the_queue) {
    start();
    nnh::DialogueQueue q = make(simple());
    q.say({.text = "x", .id = 1, .show_whole = true});
    Cinematic c;
    c.begin({.advance = bit(Button::B), .queue = &q});
    step(c, bit(Button::A)); // not its button
    CHECK(q.showing());
    step(c, bit(Button::B));
    CHECK(!q.showing());
    c.end();
}

NNH_TEST(button_held_at_begin_counts_after_release) {
    start();
    Cinematic c;
    fake::set_held_buttons(bit(Button::Start));
    frame();
    c.begin(); // START is down: the press that started the cutscene
    c.update();
    CHECK(!c.skip_requested());
    step(c, bit(Button::Start));
    CHECK(!c.skip_requested());
    step(c, 0);
    step(c, bit(Button::Start));
    CHECK(c.skip_requested());
    c.end();
}

NNH_TEST(two_modes_one_blocker) {
    start();
    Cinematic a, b;
    a.begin();
    b.begin();
    a.end();
    CHECK(nnh::input::blocked());
    nnh::input::set_blocked(true); // the game's own block is independent
    b.end();
    CHECK(nnh::input::blocked());
    nnh::input::set_blocked(false);
    CHECK(!nnh::input::blocked());
}

namespace {

class Cutscene : public nnh::Scene {
public:
    Cutscene() { mode.bind(*this); }
    void on_enter() override { mode.begin({.frames_in = 0}); }
    void update() override { ++updates; }
    Cinematic mode;
    int updates = 0;
};

} // namespace

NNH_TEST(bound_mode_over_on_scene_exit_frame) {
    start();
    Counts counts;
    {
        Cutscene s;
        nnh::scenes::push(s);
        frame();
        nnh::scenes::update_and_draw();
        CHECK(s.mode.active() && nnh::input::blocked() && s.mode.progress() == 1.0f);
        nnh::scenes::pop();
        frame();
        nnh::scenes::update_and_draw(); // the pop lands here: on_exit, then the attachment
        CHECK(!s.mode.active() && s.mode.progress() == 0.0f && !nnh::input::blocked());
        frame();
        CHECK(counts.started == 1 && counts.ended == 1);
    }
}

// Review 2026-12-07: while the debug overlay's live panel has the controls (the DevPanel blocker), A and START belong
// to the panel: the mode reads neither, and a button still held when the panel lets go counts only after its release.
NNH_TEST(dev_panel_controls_do_not_reach_mode) {
    start();
    Counts counts;
    nnh::DialogueQueue q = make(simple());
    q.say({.text = "Hello there", .id = 1});
    Cinematic c;
    c.begin({.queue = &q});
    nnh::detail::input_block(nnh::detail::InputBlocker::DevPanel, true);
    step(c, bit(Button::A));
    step(c, 0);
    step(c, bit(Button::Start));
    CHECK(!q.fully_visible() && !c.skip_requested());
    nnh::detail::input_block(nnh::detail::InputBlocker::DevPanel, false);
    step(c, bit(Button::Start)); // held from the panel's time: not a press for the mode
    CHECK(!c.skip_requested());
    step(c, 0);
    step(c, bit(Button::Start));
    CHECK(c.skip_requested());
    frame();
    CHECK(counts.skips == 1);
    c.end();
}
