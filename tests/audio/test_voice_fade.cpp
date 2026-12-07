// Voice fades (spec 035 FR-4, AC-3, Q11): a voice's own volume moves in whole frames, also during a scene transition
// while no scene updates; it waits while the voice or its group is paused, and under spec 030's held ticks (fades and
// ducks then go on from the same value); fade_out() stops the voice without SoundFinished.

#include "mixer_bodies.hpp"
#include "mixer_fixture.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/scene.hpp"
#include "nnh/transition.hpp"

using nnh::AudioGroup;
using nnh::Voice;
namespace audio = nnh::audio;
using namespace mixer_test;

namespace {

int g_finished = 0;

nnh::Subscription count_finished() {
    g_finished = 0;
    return nnh::events::subscribe<nnh::SoundFinished>([](const nnh::SoundFinished&) { ++g_finished; });
}

class Room : public nnh::Scene {
public:
    void update() override { ++updates; }
    int updates = 0;
};

} // namespace

NNH_TEST(fade_reaches_target_in_frames) {
    Sounds s = start();
    const Voice v = audio::play(s.line, {.volume = 1.0f, .loop = true});
    audio::fade(v, 0.2f, secs(10));
    frame();
    CHECK(near(platform_voice(v).params.gain_left, 0.92f));
    frames(8);
    CHECK(platform_voice(v).params.gain_left > 0.2f);
    frame();
    CHECK(near(platform_voice(v).params.gain_left, 0.2f) && audio::playing(v));
    frames(3);
    CHECK(near(platform_voice(v).params.gain_left, 0.2f));
    audio::fade(v, 0.6f, 0.0f); // no time: at once
    CHECK(near(platform_voice(v).params.gain_left, 0.6f));
    nnh::shutdown();
}

NNH_TEST(fade_out_stops_without_event) {
    Sounds s = start();
    auto sub = count_finished();
    const Voice v = audio::play(s.line, {.volume = 0.5f, .loop = true});
    audio::fade_out(v, secs(8));
    frames(7);
    CHECK(audio::playing(v) && platform_voice(v).params.gain_left > 0.0f);
    frame();
    CHECK(!audio::playing(v) && !platform_voice(v).playing);
    frames(2);
    CHECK(g_finished == 0);
    const Voice w = audio::play(s.line, {.loop = true});
    audio::fade_out(w, 0.0f); // no time: stops at once
    CHECK(!audio::playing(w));
    nnh::shutdown();
}

NNH_TEST(fade_waits_while_voice_or_group_paused) {
    Sounds s = start();
    const Voice v = audio::play(s.line, {.loop = true});
    audio::fade(v, 0.0f, secs(10));
    frames(5);
    const float half = platform_voice(v).params.gain_left;
    CHECK(near(half, 0.5f));
    audio::set_paused(v, true);
    frames(20);
    CHECK(near(platform_voice(v).params.gain_left, half));
    audio::set_paused(v, false);
    audio::set_paused(AudioGroup::Effects, true);
    frames(20);
    CHECK(near(platform_voice(v).params.gain_left, half));
    audio::set_paused(AudioGroup::Effects, false);
    frames(5);
    CHECK(near(platform_voice(v).params.gain_left, 0.0f) && audio::playing(v)); // fade(): no stop
    nnh::shutdown();
}

NNH_TEST(fade_stale_handle_does_nothing) {
    Sounds s = start();
    const Voice old = audio::play(s.line);
    audio::stop(old);
    const Voice now = audio::play(s.line, {.volume = 0.7f}); // likely the same platform voice
    audio::fade(old, 0.0f, secs(2));
    audio::fade_out(old, secs(2));
    audio::fade(Voice{}, 0.0f, 1.0f);
    frames(4);
    CHECK(audio::playing(now) && near(platform_voice(now).params.gain_left, 0.7f));
    CHECK(audio::position(old) == 0.0f);
    nnh::shutdown();
}

NNH_TEST(fade_replaced_by_set_volume) {
    Sounds s = start();
    const Voice v = audio::play(s.line, {.loop = true});
    audio::fade_out(v, secs(10));
    frames(3);
    audio::set_volume(v, 0.4f); // replaces the fade, and its stop
    frames(20);
    CHECK(audio::playing(v) && near(platform_voice(v).params.gain_left, 0.4f));
    audio::fade(v, 1.0f, secs(4));
    frames(2);
    audio::fade(v, 0.0f, secs(2)); // a later fade replaces it, from the current volume (0.7)
    frame();
    CHECK(near(platform_voice(v).params.gain_left, 0.35f));
    nnh::shutdown();
}

void mixer_bodies::fade_out_runs_during_transition_out(bool output) {
    Sounds s = start(output);
    Room first;
    Room second;
    nnh::scenes::push(first);
    frame();
    nnh::scenes::update_and_draw();
    const Voice loop = audio::play(s.line, {.loop = true});
    CHECK(nnh::transition::replace(second, {.effect = nnh::transition::fade(), .out = nnh::Frames{20}}));
    audio::fade_out(loop, secs(16));
    const int updates = first.updates;
    for (int f = 1; f <= 16; ++f) {
        frame();
        nnh::scenes::update_and_draw();
        CHECK(nnh::transition::phase() == nnh::transition::Phase::Out);
        if (f < 16) CHECK(audio::playing(loop));
    }
    CHECK(!audio::playing(loop) && first.updates == updates); // stopped before the covered frame, no scene update
    if (output) CHECK(!platform_voice(loop).playing);
    nnh::shutdown(); // the scenes leave the stack before they go
}

NNH_TEST(fade_out_runs_during_transition_out) { mixer_bodies::fade_out_runs_during_transition_out(true); }

#define NNH_Z10 0, 0, 0, 0, 0, 0, 0, 0, 0, 0

void mixer_bodies::fade_and_duck_hold_under_dev_pause(bool output) {
    if constexpr (!nnh::build::kDevToolsEnabled) return; // the debug pause is a Debug/Development tool
    using nnh::platform::kDevTogglePause;
    // The same timeline twice: without a pause, then with two pauses of 60 held ticks each in the middle.
    float fades[2][30] = {};
    float ducks[2][30] = {};
    for (int run = 0; run < 2; ++run) {
        Sounds s = start(output);
        const Voice v = audio::play(s.line, {.loop = true});
        audio::fade(v, 0.0f, secs(20));
        audio::duck(AudioGroup::Effects, {.level = 0.2f, .attack = secs(24)});
        for (int f = 0; f < 30; ++f) {
            if (run == 1 && (f == 6 || f == 7)) {
                fake::queue_dev_requests({kDevTogglePause, NNH_Z10, NNH_Z10, NNH_Z10, NNH_Z10, NNH_Z10, NNH_Z10,
                                          kDevTogglePause});
            }
            frame();
            fades[run][f] = output ? platform_voice(v).params.gain_left : 0.0f;
            ducks[run][f] = audio::duck_level(AudioGroup::Effects);
        }
        nnh::shutdown();
    }
    for (int f = 0; f < 30; ++f) CHECK(fades[0][f] == fades[1][f] && ducks[0][f] == ducks[1][f]);
    CHECK(ducks[1][23] == 0.2f && ducks[1][22] > 0.2f);
    if (output) CHECK(fades[1][19] == 0.0f && fades[1][18] > 0.0f);
}

NNH_TEST(fade_and_duck_hold_under_dev_pause_100_frames) { mixer_bodies::fade_and_duck_hold_under_dev_pause(true); }
