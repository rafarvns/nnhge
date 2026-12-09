// No allocation (spec 035 FR-12, AC-8): 600 frames of ducks, fades, rule changes, channel plays and music from memory
// call operator new 0 times and leave nnh::mem's allocations where they were.

#include "alloc_counter.hpp"
#include "mixer_fixture.hpp"
#include "nnh/memory.hpp"

using nnh::AudioGroup;
namespace audio = nnh::audio;
using namespace mixer_test;

NNH_TEST(mixer_makes_no_allocation) {
    Sounds s = start();
    nnh::Sound track = load("music/a");
    nnh::SoundChannel radio({.cut_fade = secs(2)});
    // Warm up once (the first use registers the mixer step and music; nothing is allocated either way).
    audio::duck(AudioGroup::Effects, {});
    CHECK(nnh::music::play(track).ok());
    frame();
    const std::uint64_t news = alloc_counter::news();
    const int live = nnh::mem::live_allocations();
    const nnh::Voice ambience = audio::play(s.line, {.volume = 0.5f, .loop = true});
    for (int f = 0; f < 600; ++f) {
        if (f % 120 == 0) CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Music, {.level = 0.3f}).ok());
        if (f % 120 == 60) audio::stop_ducking(AudioGroup::Dialogue, AudioGroup::Music);
        if (f % 90 == 0) CHECK(audio::duck_while(AudioGroup::Dialogue, AudioGroup::Effects, {.level = 0.5f}).ok());
        if (f % 40 == 0) radio.play(f % 80 == 0 ? s.beep : s.line);
        if (f % 50 == 0) audio::fade(ambience, f % 100 == 0 ? 0.1f : 0.9f, 0.5f);
        if (f % 70 == 0) audio::duck(AudioGroup::Interface, {.level = 0.2f, .attack = 0.1f});
        if (f % 70 == 35) audio::release_duck(AudioGroup::Interface);
        if (f % 200 == 100) CHECK(nnh::music::crossfade(track, 0.5f).ok());
        if (f % 7 == 0) fake::consume_stream(0, 1500);
        if (f % 7 == 3) fake::consume_stream(1, 1500);
        if (f % 33 == 0 && radio.playing()) fake::finish_voice(radio.voice().index); // SoundFinished
        (void)audio::duck_level(AudioGroup::Music);
        (void)radio.position();
        frame();
    }
    CHECK(alloc_counter::news() == news);
    CHECK(nnh::mem::live_allocations() == live);
    nnh::shutdown();
}
