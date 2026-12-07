// SoundChannel (spec 035 FR-6, FR-7, AC-5): at most one voice; play() replaces it quietly (at once or after a cut
// fade); pause, stop, position; the channel's group and priority.

#include "mixer_bodies.hpp"
#include "mixer_fixture.hpp"

using nnh::AudioGroup;
using nnh::SoundChannel;
using nnh::Voice;
namespace audio = nnh::audio;
using namespace mixer_test;

namespace {

int g_finished = 0;
Voice g_last{};

nnh::Subscription count_finished() {
    g_finished = 0;
    g_last = {};
    return nnh::events::subscribe<nnh::SoundFinished>([](const nnh::SoundFinished& e) {
        ++g_finished;
        g_last = e.voice;
    });
}

} // namespace

void mixer_bodies::channel_three_plays(bool output) {
    Sounds s = start(output);
    auto sub = count_finished();
    SoundChannel radio;
    const Voice one = radio.play(s.line);
    frame();
    const Voice two = radio.play(s.line);
    frame();
    const Voice three = radio.play(s.beep);
    frame();
    CHECK(!audio::playing(one) && !audio::playing(two) && audio::playing(three));
    CHECK(radio.playing() && radio.voice() == three);
    int live = 0;
    for (int i = 0; i < 24; ++i) live += output && fake::state().voices[i].playing ? 1 : 0;
    if (output) CHECK(live == 1);
    CHECK(g_finished == 0);
    finish(three, output);
    CHECK(g_finished == 1 && g_last == three);
    CHECK(!radio.playing() && radio.voice() == Voice{});
    nnh::shutdown();
}

NNH_TEST(channel_three_plays_one_voice_one_event) { mixer_bodies::channel_three_plays(true); }

void mixer_bodies::channel_position_holds_while_paused(bool output) {
    Sounds s = start(output);
    SoundChannel radio;
    radio.play(s.line);
    CHECK(radio.position() == 0.0f);
    frames(6);
    if (output) fake::set_voice_position(radio.voice().index, 1600); // where the "hardware" got: 0.1 s
    const float a = radio.position();
    CHECK(near(a, 0.1f, 1e-3f));
    radio.set_paused(true);
    CHECK(radio.paused() && radio.playing());
    if (output) CHECK(platform_voice(radio.voice()).paused);
    frames(30);
    CHECK(radio.position() == a);
    radio.set_paused(false);
    frames(6);
    if (output) fake::set_voice_position(radio.voice().index, 3200);
    CHECK(near(radio.position(), 0.2f, 1e-3f));
    radio.stop();
    CHECK(!radio.playing() && radio.position() == 0.0f);
    nnh::shutdown();
}

NNH_TEST(channel_position_grows_and_holds_while_paused) { mixer_bodies::channel_position_holds_while_paused(true); }

void mixer_bodies::channel_cut_fade(bool output) {
    Sounds s = start(output);
    auto sub = count_finished();
    SoundChannel radio({.cut_fade = secs(4)});
    const Voice one = radio.play(s.line, {.volume = 0.8f});
    frame();
    const Voice two = radio.play(s.line);
    CHECK(radio.voice() == two && audio::playing(one)); // the replaced voice fades out
    float last = 0.8f;
    for (int f = 1; f <= 3; ++f) {
        frame();
        CHECK(audio::playing(one));
        if (output) {
            const float gain = platform_voice(one).params.gain_left;
            CHECK(gain < last && gain > 0.0f);
            last = gain;
        }
    }
    frame();
    CHECK(!audio::playing(one) && audio::playing(two) && g_finished == 0);
    finish(two, output);
    CHECK(g_finished == 1 && g_last == two);
    nnh::shutdown();
}

NNH_TEST(channel_cut_fade_reaches_0_and_publishes_nothing) { mixer_bodies::channel_cut_fade(true); }

NNH_TEST(channel_cut_fade_voice_ending_is_quiet) {
    Sounds s = start();
    auto sub = count_finished();
    SoundChannel radio({.cut_fade = secs(10)});
    const Voice one = radio.play(s.beep);
    frame();
    radio.play(s.beep);
    frames(2);
    fake::finish_voice(one.index); // it reaches its end during the fade
    frame();
    CHECK(!audio::playing(one) && g_finished == 0);
    nnh::shutdown();
}

NNH_TEST(channel_paused_starts_next_paused) {
    Sounds s = start();
    SoundChannel radio;
    radio.set_paused(true); // nothing plays yet: the next voice starts paused
    const Voice one = radio.play(s.line);
    CHECK(platform_voice(one).paused && radio.paused() && radio.playing());
    const Voice two = radio.play(s.beep);
    CHECK(platform_voice(two).paused);
    radio.set_paused(false);
    CHECK(!platform_voice(two).paused);
    frames(2);
    CHECK(audio::playing(two));
    nnh::shutdown();
}

// Review 2026-12-07: a paused voice is silent, so a replaced one is cut at once even with a cut fade; else its fade
// waited on its pause for ever (the channel resumes only its new voice) and the voice was never freed.
NNH_TEST(channel_paused_with_cut_fade_frees_the_replaced_voice) {
    Sounds s = start();
    auto sub = count_finished();
    SoundChannel radio({.cut_fade = secs(4)});
    const Voice one = radio.play(s.line);
    radio.set_paused(true);
    const Voice two = radio.play(s.line);
    CHECK(!audio::playing(one) && audio::playing(two));
    radio.set_paused(false);
    frames(8);
    CHECK(!audio::playing(one) && audio::playing(two) && g_finished == 0);
    nnh::shutdown();
}

NNH_TEST(channel_uses_its_group_and_priority) {
    Sounds s = start(true, {.audio = {.voices = 1}});
    SoundChannel ui({.group = AudioGroup::Interface, .priority = 7});
    const Voice click = ui.play(s.line, {.volume = 0.5f, .group = AudioGroup::Effects, .priority = 255});
    audio::set_volume(AudioGroup::Interface, 0.5f);
    CHECK(near(platform_voice(click).params.gain_left, 0.25f)); // the Interface group's volume, not Effects'
    CHECK(audio::play(s.beep, {.priority = 6}).generation == 0); // lower than the channel's 7: dropped
    const Voice effect = audio::play(s.beep, {.priority = 7});    // equal: replaces it
    CHECK(effect.generation != 0 && !ui.playing() && ui.voice() == Voice{});
    SoundChannel empty;
    CHECK(empty.play(nnh::Sound{}).generation == 0 && !empty.playing());
    empty.stop();
    empty.set_paused(true);
    nnh::shutdown();
}
