// Silence and misuse (spec 035 FR-11, AC-8): AC-1 to AC-5's bodies again without audio output (ducks and fades advance,
// channels track their voice, events are published, queries answer); out-of-range levels and targets are clamped; a
// negative or NaN time asserts in Debug/Development and counts as 0 in Release.

#include "crash/crash_internal.hpp"
#include "mixer_bodies.hpp"
#include "mixer_fixture.hpp"
#include "nnh/build.hpp"

using nnh::AudioGroup;
using nnh::Voice;
namespace audio = nnh::audio;
using namespace mixer_test;

namespace {

bool asserts_or_is_ignored(void (*fn)()) {
    nnh::detail::crash_install();
    return fake::run_expecting_crash(fn) == nnh::build::kAssertsEnabled;
}

Voice g_voice{};

} // namespace

NNH_TEST(silent_ducks_fades_channels_work) {
    mixer_bodies::duck_reads_level_on_frame_12(false);
    mixer_bodies::rules_two_lines_never_raise_music(false);
    mixer_bodies::rules_paused_voice_releases(false);
    mixer_bodies::fade_out_runs_during_transition_out(false);
    mixer_bodies::fade_and_duck_hold_under_dev_pause(false);
    mixer_bodies::groups_effects_paused_others_play(false);
    mixer_bodies::channel_three_plays(false);
    mixer_bodies::channel_position_holds_while_paused(false);
    mixer_bodies::channel_cut_fade(false);
}

NNH_TEST(clamps_level_and_target) {
    Sounds s = start();
    audio::duck(AudioGroup::Music, {.level = 1.5f, .attack = 0.0f});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f);
    audio::duck(AudioGroup::Music, {.level = -3.0f, .attack = 0.0f});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.0f);
    const Voice v = audio::play(s.line, {.loop = true});
    audio::fade(v, -1.0f, secs(2));
    frames(2);
    CHECK(platform_voice(v).params.gain_left == 0.0f && audio::playing(v)); // fade(), not fade_out(): still plays
    audio::fade(v, 7.0f, 0.0f);
    CHECK(platform_voice(v).params.gain_left == 1.0f);
    audio::duck(static_cast<AudioGroup>(9), {}); // not a group: nothing
    CHECK(audio::duck_level(static_cast<AudioGroup>(9)) == 1.0f);
    nnh::shutdown();
}

NNH_TEST(negative_and_nan_time_assert_or_are_0) {
    Sounds s = start();
    g_voice = audio::play(s.line, {.loop = true});
    CHECK(asserts_or_is_ignored([] { audio::fade(g_voice, 0.25f, -1.0f); }));
    CHECK(asserts_or_is_ignored([] { audio::fade_out(g_voice, std::nanf("")); }));
    CHECK(asserts_or_is_ignored([] { audio::duck(AudioGroup::Music, {.level = 0.5f, .attack = -0.5f}); }));
    CHECK(asserts_or_is_ignored([] { (void)audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {.hold = std::nanf("")}); }));
    if constexpr (!nnh::build::kAssertsEnabled) {
        // Release: each time counted as 0 — the fade applied at once, the fade_out stopped the voice.
        CHECK(!audio::playing(g_voice));
        frame();
        CHECK(audio::duck_level(AudioGroup::Music) == 0.5f);
    }
    nnh::shutdown();
}

namespace {
const nnh::Sound* g_cut_line = nullptr;
nnh::SoundChannel g_radio;
} // namespace

// Review 2026-12-07: a channel's cut fade is a time too (FR-11): negative or NaN asserts, else counts as 0 (a cut).
NNH_TEST(channel_negative_cut_fade_asserts_or_cuts) {
    Sounds s = start();
    g_cut_line = &s.line;
    for (float bad : {-0.5f, std::nanf("")}) {
        g_radio = nnh::SoundChannel({.cut_fade = bad});
        g_voice = g_radio.play(s.line);
        CHECK(asserts_or_is_ignored([] { g_radio.play(*g_cut_line); }));
        if constexpr (!nnh::build::kAssertsEnabled) CHECK(!audio::playing(g_voice) && g_radio.playing());
        g_radio.stop();
    }
    nnh::shutdown();
}
