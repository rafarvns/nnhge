// The fourth mixer group (spec 035 FR-5, AC-4, Q1): Interface, appended after Dialogue; the three old groups keep their
// values; pausing the effects leaves the interface and the speech playing, each with its own volume.

#include "mixer_bodies.hpp"
#include "mixer_fixture.hpp"

using nnh::AudioGroup;
namespace audio = nnh::audio;
using namespace mixer_test;

NNH_TEST(groups_old_values_unchanged) {
    static_assert(static_cast<int>(AudioGroup::Effects) == 0);
    static_assert(static_cast<int>(AudioGroup::Music) == 1);
    static_assert(static_cast<int>(AudioGroup::Dialogue) == 2);
    static_assert(static_cast<int>(AudioGroup::Interface) == 3);
    static_assert(nnh::kAudioGroupCount == 4);
    Sounds s = start();
    for (int g = 0; g < nnh::kAudioGroupCount; ++g) {
        CHECK(audio::volume(static_cast<AudioGroup>(g)) == 1.0f && !audio::paused(static_cast<AudioGroup>(g)));
        CHECK(audio::duck_level(static_cast<AudioGroup>(g)) == 1.0f);
    }
    nnh::shutdown();
}

void mixer_bodies::groups_effects_paused_others_play(bool output) {
    Sounds s = start(output);
    const nnh::Voice effect = audio::play(s.line, {.loop = true});
    const nnh::Voice click = audio::play(s.beep, {.group = AudioGroup::Interface});
    const nnh::Voice speech = audio::play(s.line, {.group = AudioGroup::Dialogue});
    audio::set_paused(AudioGroup::Effects, true);
    audio::set_volume(AudioGroup::Interface, 0.5f);
    audio::set_volume(AudioGroup::Dialogue, 0.25f);
    frames(3);
    CHECK(audio::playing(effect) && audio::playing(click) && audio::playing(speech));
    CHECK(audio::paused(AudioGroup::Effects) && !audio::paused(AudioGroup::Interface) && !audio::paused(AudioGroup::Dialogue));
    if (output) {
        CHECK(platform_voice(effect).paused && !platform_voice(click).paused && !platform_voice(speech).paused);
        CHECK(near(platform_voice(click).params.gain_left, 0.5f) && near(platform_voice(speech).params.gain_left, 0.25f));
    }
    // Without output the clock runs only for the unpaused ones: the click (0.5 s) ends, the paused effect does not.
    finish(click, output);
    CHECK(!audio::playing(click) && audio::playing(effect));
    nnh::shutdown();
}

NNH_TEST(groups_effects_paused_interface_and_dialogue_play) { mixer_bodies::groups_effects_paused_others_play(true); }
