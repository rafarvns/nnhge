// Duck rules (spec 035 FR-3, AC-2, Q3): "while a voice of S plays, duck T", at most kMaxDuckRules, named by their pair.
// A rule that starts sounding goes down from where it is; one that stops sounding holds, then releases; paused voices
// don't sound; the lowest level wins.

#include "mixer_bodies.hpp"
#include "mixer_fixture.hpp"

using nnh::AudioGroup;
using nnh::ErrorCode;
using nnh::Voice;
namespace audio = nnh::audio;
using namespace mixer_test;

namespace {

/// Plays the frames up to `last` (1-based, counted by the caller), ending `v` on frame `end` as the platform (with
/// output) or its 0.5 s clock (without) would.
void run(int& frame_no, int last, Voice v, int end, bool output, void (*each)(int)) {
    while (frame_no < last) {
        ++frame_no;
        if (output && frame_no == end) fake::finish_voice(v.index);
        frame();
        each(frame_no);
    }
}

} // namespace

void mixer_bodies::rules_two_lines_never_raise_music(bool output) {
    Sounds s = start(output);
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music,
                            {.level = 0.3f, .attack = secs(9), .hold = secs(50), .release = secs(40)})
              .ok());
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Effects,
                            {.level = 0.5f, .attack = secs(9), .hold = secs(50), .release = secs(40)})
              .ok());
    // Line A: frames 1-30 (the beep lasts 0.5 s). Line B starts 30 frames after A ended and lasts to frame 90.
    int n = 0;
    const Voice a = audio::play(s.beep, {.group = AudioGroup::Dialogue});
    run(n, 9, a, 30, output, [](int) {});
    CHECK(audio::duck_level(AudioGroup::Music) == 0.3f && audio::duck_level(AudioGroup::Effects) == 0.5f);
    run(n, 60, a, 30, output, [](int) { CHECK(audio::duck_level(AudioGroup::Music) == 0.3f); });
    CHECK(!audio::playing(a));
    const Voice b = audio::play(s.beep, {.group = AudioGroup::Dialogue});
    run(n, 90, b, 90, output, [](int) { CHECK(audio::duck_level(AudioGroup::Music) == 0.3f); });
    CHECK(!audio::playing(b));
    // B ended on frame 90: the hold (50) and the release (40) count from that frame, so 1 again on frame 179.
    run(n, 178, b, 0, output, [](int f) {
        const float d = audio::duck_level(AudioGroup::Music);
        CHECK(f <= 139 ? d == 0.3f : (d > 0.3f && d < 1.0f));
    });
    run(n, 179, b, 0, output, [](int) {});
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f && audio::duck_level(AudioGroup::Effects) == 1.0f);
    nnh::shutdown();
}

NNH_TEST(rules_two_lines_30_frames_apart_never_raise_music) { mixer_bodies::rules_two_lines_never_raise_music(true); }

NNH_TEST(rules_back_to_1_hold_plus_release_after_the_last) {
    Sounds s = start();
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music,
                            {.level = 0.2f, .attack = 0.0f, .hold = secs(5), .release = secs(7)})
              .ok());
    const Voice v = audio::play(s.line, {.group = AudioGroup::Dialogue});
    frames(3);
    CHECK(audio::duck_level(AudioGroup::Music) == 0.2f);
    fake::finish_voice(v.index);
    frames(11); // the end's frame is the first of the 12
    CHECK(audio::duck_level(AudioGroup::Music) < 1.0f);
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f);
    nnh::shutdown();
}

void mixer_bodies::rules_paused_voice_releases(bool output) {
    Sounds s = start(output);
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music,
                            {.level = 0.3f, .attack = 0.0f, .hold = 0.0f, .release = secs(10)})
              .ok());
    const Voice v = audio::play(s.line, {.loop = true, .group = AudioGroup::Dialogue});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.3f);
    audio::set_paused(v, true);
    frames(9);
    CHECK(audio::duck_level(AudioGroup::Music) > 0.3f && audio::duck_level(AudioGroup::Music) < 1.0f);
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f);
    audio::set_paused(v, false);
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.3f);
    audio::set_paused(AudioGroup::Dialogue, true); // its group paused: the same
    frames(10);
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f);
    nnh::shutdown();
}

NNH_TEST(rules_paused_voice_releases) { mixer_bodies::rules_paused_voice_releases(true); }

NNH_TEST(rules_lowest_level_wins) {
    Sounds s = start();
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {.level = 0.5f, .attack = 0.0f}).ok());
    CHECK(audio::duck_while(AudioGroup::Interface, AudioGroup::Music, {.level = 0.2f, .attack = 0.0f}).ok());
    audio::play(s.line, {.loop = true, .group = AudioGroup::Dialogue});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.5f);
    audio::play(s.line, {.loop = true, .group = AudioGroup::Interface});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.2f);
    audio::duck(AudioGroup::Music, {.level = 0.1f, .attack = 0.0f}); // the manual duck is one more
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.1f);
    CHECK(audio::duck_level(AudioGroup::Effects) == 1.0f);
    nnh::shutdown();
}

NNH_TEST(rules_fifth_is_limit_reached) {
    Sounds s = start();
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {}).ok());
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Effects, {}).ok());
    CHECK(audio::duck_while(AudioGroup::Interface, AudioGroup::Music, {}).ok());
    CHECK(audio::duck_while(AudioGroup::Effects, AudioGroup::Music, {}).ok());
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {.level = 0.1f}).ok()); // replaces: still 4
    CHECK(audio::duck_while(AudioGroup::Interface, AudioGroup::Effects, {}).error().code == ErrorCode::LimitReached);
    audio::stop_ducking(AudioGroup::Effects, AudioGroup::Music);
    CHECK(audio::duck_while(AudioGroup::Interface, AudioGroup::Effects, {}).ok()); // room again
    nnh::shutdown();
}

NNH_TEST(rules_same_pair_replaces) {
    Sounds s = start();
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {.level = 0.5f, .attack = 0.0f}).ok());
    audio::play(s.line, {.loop = true, .group = AudioGroup::Dialogue});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.5f);
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {.level = 0.2f, .attack = secs(3)}).ok());
    frame();
    CHECK(near(audio::duck_level(AudioGroup::Music), 0.4f)); // from 0.5, not from 1
    frames(2);
    CHECK(audio::duck_level(AudioGroup::Music) == 0.2f);
    nnh::shutdown();
}

NNH_TEST(rules_same_group_is_invalid) {
    nnh::shutdown();
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {}).error().code == ErrorCode::Unsupported);
    Sounds s = start();
    CHECK(audio::duck_while(AudioGroup::Music, AudioGroup::Music, {}).error().code == ErrorCode::InvalidArgument);
    CHECK(audio::duck_while(static_cast<AudioGroup>(9), AudioGroup::Music, {}).error().code == ErrorCode::InvalidArgument);
    nnh::shutdown();
}

NNH_TEST(rules_stop_ducking_releases) {
    Sounds s = start();
    CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music,
                            {.level = 0.3f, .attack = 0.0f, .hold = secs(10), .release = secs(10)})
              .ok());
    audio::play(s.line, {.loop = true, .group = AudioGroup::Dialogue});
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 0.3f);
    audio::stop_ducking(AudioGroup::Dialogue, AudioGroup::Music);
    frames(10);
    CHECK(audio::duck_level(AudioGroup::Music) == 0.3f); // the rule's hold
    frames(9);
    CHECK(audio::duck_level(AudioGroup::Music) > 0.3f && audio::duck_level(AudioGroup::Music) < 1.0f);
    frame();
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f); // the voice still plays: no rule any more
    frames(5);
    CHECK(audio::duck_level(AudioGroup::Music) == 1.0f);
    audio::stop_ducking(AudioGroup::Dialogue, AudioGroup::Music); // no rule: nothing
    nnh::shutdown();
}
