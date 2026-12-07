// Where a voice is (spec 035 FR-7): the platform's sample position with audio output, the silent clock (rate × pitch,
// held while paused, wrapped for loops) without it; 0 for a stale handle. For presentation, not determinism.

#include "mixer_fixture.hpp"

using nnh::Voice;
namespace audio = nnh::audio;
using namespace mixer_test;

NNH_TEST(position_from_platform) {
    Sounds s = start();
    const Voice v = audio::play(s.line); // 16 kHz
    CHECK(audio::position(v) == 0.0f);
    fake::set_voice_position(v.index, 8000);
    CHECK(near(audio::position(v), 0.5f));
    fake::set_voice_position(v.index, 4000);
    CHECK(near(audio::position(v), 0.25f));
    nnh::shutdown();
}

NNH_TEST(position_wraps_a_loop) {
    Sounds s = start(false);
    const Voice v = audio::play(s.line, {.loop = true}); // 1 s
    frames(90);
    CHECK(near(audio::position(v), 0.5f, 1e-3f));
    const Voice once = audio::play(s.beep); // 0.5 s, ends: the last position until then
    frames(15);
    CHECK(near(audio::position(once), 0.25f, 1e-3f));
    nnh::shutdown();
}

NNH_TEST(position_silent_clock_with_pitch) {
    Sounds s = start(false);
    const Voice v = audio::play(s.line, {.pitch = 2.0f, .loop = true});
    frames(15); // 0.25 s at double speed: 0.5 s of the clip
    CHECK(near(audio::position(v), 0.5f, 1e-3f));
    audio::set_paused(v, true);
    frames(30);
    CHECK(near(audio::position(v), 0.5f, 1e-3f)); // held while paused
    audio::set_paused(v, false);
    audio::set_pitch(v, 1.0f);
    frames(6);
    CHECK(near(audio::position(v), 0.6f, 1e-3f));
    nnh::shutdown();
}

NNH_TEST(position_stale_is_0) {
    Sounds s = start();
    const Voice v = audio::play(s.line);
    fake::set_voice_position(v.index, 8000);
    audio::stop(v);
    CHECK(audio::position(v) == 0.0f && audio::position(Voice{}) == 0.0f);
    nnh::shutdown();
    CHECK(audio::position(v) == 0.0f);
}
