// Pause, the debug pause and scene binding (spec 036 FR-7, AC-3; D30, D52): a paused queue keeps its elapsed frames; a
// bound queue advances right before its scene's update without a call and is empty after on_exit; the engine's debug
// pause runs no game frame, so a bound queue (and its voice, held by the audio module) waits.

#include "dialogue_fixture.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/scene.hpp"

using namespace dialogue_test;
using nnh::DialogueQueue;

namespace {

/// One frame with the scene stack updated (as nnh::run does).
void scene_frames(int n) {
    for (int i = 0; i < n; ++i) {
        frame();
        nnh::scenes::update_and_draw();
    }
}

class Talk : public nnh::Scene {
public:
    Talk() : q(make(simple())) { q.bind(*this); }
    void update() override { seen = q.elapsed(); }
    void on_exit() override { exited_showing = q.showing(); }
    DialogueQueue q;
    int seen = -1;
    bool exited_showing = false;
};

} // namespace

NNH_TEST(paused_100_frames_keeps_elapsed) {
    start();
    DialogueQueue q = make(simple());
    q.say({.text = "a", .id = 1});
    q.say({.text = "b", .id = 2});
    updates(q, 30);
    q.set_paused(true);
    updates(q, 100);
    CHECK(q.elapsed() == 30 && q.id() == 1 && q.paused() && q.just_started() == false);
    q.set_paused(false);
    updates(q, 30);
    CHECK(!q.showing()); // ended on its 60th frame, the breath follows
}

NNH_TEST(bound_advances_without_call) {
    start();
    Talk s;
    nnh::scenes::push(s);
    s.q.say({.text = "hello", .id = 1});
    scene_frames(3);
    CHECK(s.seen == 3 && s.q.elapsed() == 3); // updated right before the scene
    nnh::scenes::pop();
    scene_frames(1);
}

NNH_TEST(bound_empty_after_on_exit) {
    Voices v = start();
    {
        Talk s;
        nnh::scenes::push(s);
        s.q.say({.text = "hello", .voice = &v.ninety, .id = 1});
        s.q.say({.text = "again", .id = 2});
        scene_frames(2);
        nnh::scenes::pop();
        scene_frames(1);
        CHECK(s.exited_showing && s.q.idle() && !s.q.showing() && s.q.waiting() == 0);
        int playing = 0;
        for (const auto& fv : fake::state().voices) playing += fv.playing ? 1 : 0;
        CHECK(playing == 0);
        s.q.say({.text = "back", .id = 3}); // usable again
        CHECK(s.q.id() == 3);
    }
}

NNH_TEST(dev_pause_holds_queue_and_voice) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    Voices v = start();
    Talk s;
    nnh::scenes::push(s);
    s.q.say({.text = "hello", .voice = &v.ninety, .id = 1});
    scene_frames(5);
    CHECK(s.q.elapsed() == 5);
    const std::uint32_t t = nnh::platform::kDevTogglePause;
    fake::queue_dev_requests({t, 0, 0, 0, 0, 0, 0, 0, 0, 0, t});
    scene_frames(1); // ten paused ticks inside nnh::frame(), then one game frame
    CHECK(s.q.elapsed() == 6);
    int playing = 0;
    for (const auto& fv : fake::state().voices) playing += fv.playing ? 1 : 0;
    CHECK(playing == 1);
    nnh::scenes::pop();
    scene_frames(1);
}
