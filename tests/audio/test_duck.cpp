// Ducking a group (spec 035 FR-1, FR-2, AC-1): the duck envelope in whole frames (audio/duck.hpp), and the manual duck
// API on the fake platform: voice × group × duck × master, volume(group) untouched, streamed music moves with it.

#include "audio/duck.hpp"
#include "mixer_bodies.hpp"
#include "mixer_fixture.hpp"

using nnh::AudioGroup;
using nnh::Duck;
using nnh::detail::DuckEnvelope;
using nnh::detail::DuckFrames;
namespace audio = nnh::audio;
using namespace mixer_test;

NNH_TEST(duck_reaches_level_on_attack_frame) {
    DuckEnvelope e;
    CHECK(e.value() == 1.0f && e.phase() == DuckEnvelope::Phase::Idle);
    e.down({0.3f, 12, 50, 40});
    for (int i = 1; i < 12; ++i) {
        e.step();
        CHECK(e.value() > 0.3f && e.value() < 1.0f);
    }
    e.step();
    CHECK(e.value() == 0.3f);
    e.step();
    CHECK(e.value() == 0.3f && e.phase() == DuckEnvelope::Phase::Down); // down until released
}

NNH_TEST(duck_release_hold_50_release_40_is_1_on_frame_90) {
    DuckEnvelope e;
    e.down({0.3f, 0, 50, 40});
    CHECK(e.value() == 0.3f); // attack 0: down at once
    e.release();
    CHECK(e.phase() == DuckEnvelope::Phase::Holding);
    for (int frame = 1; frame <= 90; ++frame) {
        e.step();
        if (frame <= 50) CHECK(e.value() == 0.3f);
        if (frame > 50 && frame < 90) CHECK(e.value() > 0.3f && e.value() < 1.0f);
    }
    CHECK(e.value() == 1.0f && e.phase() == DuckEnvelope::Phase::Idle);
    e.step();
    CHECK(e.value() == 1.0f);
}

NNH_TEST(duck_new_request_starts_from_current) {
    DuckEnvelope e;
    e.down({0.2f, 10, 0, 20});
    for (int i = 0; i < 10; ++i) e.step();
    e.release(); // hold 0: up at once, over 20 frames
    for (int i = 0; i < 10; ++i) e.step();
    const float middle = e.value();
    CHECK(middle > 0.55f && middle < 0.65f);
    e.down({0.2f, 10, 0, 20}); // no jump: from the current value
    CHECK(e.value() == middle);
    e.step();
    CHECK(e.value() < middle && e.value() > 0.2f);
    // A request to a higher level moves up from the current one, too.
    DuckEnvelope f;
    f.down({0.2f, 0, 0, 0});
    f.down({0.6f, 4, 0, 0});
    f.step();
    CHECK(near(f.value(), 0.3f));
}

NNH_TEST(duck_attack_goes_on_during_hold) {
    DuckEnvelope e;
    e.down({0.0f, 20, 30, 10});
    for (int i = 0; i < 5; ++i) e.step();
    e.release();
    for (int i = 0; i < 15; ++i) e.step(); // frame 20 of the attack
    CHECK(e.value() == 0.0f && e.phase() == DuckEnvelope::Phase::Holding);
    for (int i = 0; i < 15; ++i) e.step(); // hold of 30 ends
    CHECK(e.phase() == DuckEnvelope::Phase::Up);
    for (int i = 0; i < 10; ++i) e.step();
    CHECK(e.value() == 1.0f && e.phase() == DuckEnvelope::Phase::Idle);
    // A release while idle or already releasing changes nothing.
    e.release();
    CHECK(e.phase() == DuckEnvelope::Phase::Idle);
}

NNH_TEST(duck_frames_from_a_duck_clamp_and_round) {
    const DuckFrames d = nnh::detail::to_frames(Duck{.level = 1.5f, .attack = 0.2f, .hold = 0.5f, .release = 1.0f});
    CHECK(d.level == 1.0f && d.attack == 12 && d.hold == 30 && d.release == 60);
    CHECK(nnh::detail::to_frames(Duck{.level = -2.0f}).level == 0.0f);
}

// --- AC-1 on the fake platform (bodies shared with test_audio_misuse.cpp) ----------------------------------------

void mixer_bodies::duck_reads_level_on_frame_12(bool output) {
    Sounds s = start(output);
    audio::set_volume(AudioGroup::Music, 0.8f);
    audio::duck(AudioGroup::Music, {.level = 0.3f, .attack = secs(12), .hold = secs(50), .release = secs(40)});
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f); // seen by the next frame's step
    for (int i = 1; i < 12; ++i) {
        frame();
        CHECK(audio::duck_level(AudioGroup::Music) > 0.3f);
    }
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.3f);
    CHECK(audio::volume(AudioGroup::Music) == 0.8f); // the player's setting is untouched
    CHECK(audio::duck_level(AudioGroup::Effects) == 1.0f);
    audio::release_duck(AudioGroup::Music);
    for (int f = 1; f <= 90; ++f) {
        frame();
        const float d = audio::duck_level(AudioGroup::Music);
        CHECK(d <= 1.0f);
        if (f <= 50) CHECK(d == 0.3f);
        if (f > 50 && f < 90) CHECK(d < 1.0f);
    }
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f && audio::volume(AudioGroup::Music) == 0.8f);
    nnh::shutdown();
}

NNH_TEST(duck_reads_0_3_on_frame_12_and_volume_unchanged) { mixer_bodies::duck_reads_level_on_frame_12(true); }

NNH_TEST(duck_fake_gain_follows_every_frame) {
    Sounds s = start();
    audio::set_volume(AudioGroup::Effects, 0.8f);
    audio::set_master_volume(0.5f);
    const nnh::Voice v = audio::play(s.line, {.volume = 0.5f, .loop = true});
    const nnh::Voice other = audio::play(s.line, {.volume = 0.5f, .loop = true, .group = AudioGroup::Dialogue});
    audio::duck(AudioGroup::Effects, {.level = 0.25f, .attack = secs(10), .hold = 0.0f, .release = secs(6)});
    for (int f = 0; f < 30; ++f) {
        if (f == 15) audio::release_duck(AudioGroup::Effects);
        frame();
        const float expected = 0.5f * 0.8f * audio::duck_level(AudioGroup::Effects) * 0.5f;
        CHECK(near(platform_voice(v).params.gain_left, expected) && near(platform_voice(v).params.gain_right, expected));
        CHECK(near(platform_voice(other).params.gain_left, 0.25f)); // another group: no duck
    }
    CHECK(audio::duck_level(AudioGroup::Effects) == 1.0f);
    // A voice started while its group is ducked starts at the ducked gain.
    audio::duck(AudioGroup::Effects, {.level = 0.5f, .attack = 0.0f});
    frame();
    const nnh::Voice later = audio::play(s.beep);
    CHECK(near(platform_voice(later).params.gain_left, 0.8f * 0.5f * 0.5f));
    nnh::shutdown();
}

NNH_TEST(duck_moves_streamed_music) {
    Sounds s = start();
    CHECK(nnh::music::play("music/a").ok());
    audio::duck(AudioGroup::Music, {.level = 0.3f, .attack = secs(12)});
    frames(6);
    const float half = fake::state().streams[0].params.gain_left;
    CHECK(half < 1.0f && half > 0.3f);
    frames(6);
    CHECK(near(fake::state().streams[0].params.gain_left, 0.3f));
    nnh::music::set_volume(0.5f); // a later send keeps the duck
    CHECK(near(fake::state().streams[0].params.gain_left, 0.15f));
    nnh::shutdown();
}
