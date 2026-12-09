// The sound kind of hot reload (spec 031 T5.2, FR-7, FR-9, Q7): a reloaded WAV keeps the game's Sound handle with the
// new samples (duration); voices playing it stop with SoundFinished in that frame; the next play uses the new samples;
// a broken file refuses the batch and keeps the old sound.

#include <cstring>

#include "../reload/reload_fixture.hpp"
#include "audio/audio_internal.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "nnh/events.hpp"

using reload_test::Put;

namespace {

std::uint8_t g_short[64 + 8000 * 2];
std::uint8_t g_long[64 + 16000 * 2];
std::size_t g_short_size = 0, g_long_size = 0;

void start_sounds(char* index, std::size_t capacity) {
    g_short_size = audio_test::make_wav(g_short, 1, 16, 8000, 8000, [](std::uint32_t) { return 100; });
    g_long_size = audio_test::make_wav(g_long, 1, 16, 8000, 16000, [](std::uint32_t) { return 200; });
    const Put assets[] = {Put{"sfx/blip.wav", g_short, g_short_size}};
    reload_test::start(assets, 1, index, capacity);
}

} // namespace

NNH_TEST(sound_reload_same_handle_new_samples_and_voices_stopped) {
    RELOAD_DEV_ONLY();
    char index[64];
    start_sounds(index, sizeof index);
    {
        auto loaded = nnh::load_sound("sfx/blip");
        CHECK(loaded.ok());
        nnh::Sound blip = std::move(loaded.value());
        CHECK(blip.duration() == 1.0f);
        const nnh::platform::SampleHandle before = nnh::detail::sound_sample(blip);
        const nnh::Voice v = nnh::audio::play(blip);
        struct Seen {
            int finished = 0;
            nnh::Voice last;
        } seen;
        auto sub = nnh::events::subscribe<nnh::SoundFinished>([&seen](const nnh::SoundFinished& e) {
            ++seen.finished;
            seen.last = e.voice;
        });
        CHECK(nnh::frame());
        CHECK(seen.finished == 0);
        const Put batch[] = {Put{"sfx/blip.wav", g_long, g_long_size}};
        reload_test::send_batch(1, batch, 1);
        for (int i = 0; i < 5 && nnh::assets::reload_count() == 0; ++i) CHECK(nnh::frame()); // 32 KB: a few frames
        CHECK(nnh::assets::reload_count() == 1);
        CHECK(seen.finished == 1 && seen.last == v); // stopped at the reload point, in that frame
        CHECK(blip.valid());
        CHECK(blip.duration() == 2.0f);
        CHECK(nnh::detail::sound_sample(blip) != before);
        const nnh::Voice again = nnh::audio::play(blip);
        CHECK(again.generation != 0); // the next play uses the new samples
    }
    nnh::shutdown();
}

// Review 2026-12-07: a voice a SoundChannel replaced (fading out quietly) publishes nothing when its Sound is reloaded;
// the channel's live voice does (spec 035 FR-6 with spec 031 Q7).
NNH_TEST(sound_reload_keeps_a_replaced_channel_voice_quiet) {
    RELOAD_DEV_ONLY();
    char index[64];
    start_sounds(index, sizeof index);
    {
        nnh::Sound blip = std::move(nnh::load_sound("sfx/blip").value());
        nnh::SoundChannel radio({.cut_fade = 1.0f});
        const nnh::Voice first = radio.play(blip);
        const nnh::Voice second = radio.play(blip); // `first` fades out over a second, quietly
        CHECK(nnh::audio::playing(first) && nnh::audio::playing(second));
        struct Seen {
            int finished = 0;
            nnh::Voice last;
        } seen;
        auto sub = nnh::events::subscribe<nnh::SoundFinished>([&seen](const nnh::SoundFinished& e) {
            ++seen.finished;
            seen.last = e.voice;
        });
        const Put batch[] = {Put{"sfx/blip.wav", g_long, g_long_size}};
        reload_test::send_batch(1, batch, 1);
        for (int i = 0; i < 5 && nnh::assets::reload_count() == 0; ++i) CHECK(nnh::frame());
        CHECK(nnh::assets::reload_count() == 1);
        CHECK(!nnh::audio::playing(first) && !nnh::audio::playing(second));
        CHECK(seen.finished == 1 && seen.last == second);
    }
    nnh::shutdown();
}

namespace {

std::uint8_t g_new[64 + 16000 * 2];

/// A Sound "sfx/blip" (8000 frames, value = frame) playing as looping music; 4096 frames consumed and refilled, so
/// 20480 frames were submitted (position 4480 in the track); then the file is reloaded with `frames` frames whose value
/// is 0x4000 + frame. @return the stream log's value at frame 20480 (the first one decoded after the reload).
int reload_music_from_memory(std::uint32_t frames) {
    char index[64];
    g_short_size = audio_test::make_wav(g_short, 1, 16, 8000, 8000, [](std::uint32_t i) { return int(i); });
    const std::size_t new_size =
        audio_test::make_wav(g_new, 1, 16, 8000, frames, [](std::uint32_t i) { return 0x4000 + int(i); });
    const Put assets[] = {Put{"sfx/blip.wav", g_short, g_short_size}};
    reload_test::start(assets, 1, index, sizeof index);
    int value = -1;
    {
        nnh::Sound blip = std::move(nnh::load_sound("sfx/blip").value());
        int finished = 0;
        auto sub = nnh::events::subscribe<nnh::MusicFinished>([&finished](const nnh::MusicFinished&) { ++finished; });
        CHECK(nnh::music::play(blip).ok());
        nnh::platform_fake::consume_stream(0, 4096);
        CHECK(nnh::frame());
        const Put batch[] = {Put{"sfx/blip.wav", g_new, new_size}};
        reload_test::send_batch(1, batch, 1);
        for (int i = 0; i < 5 && nnh::assets::reload_count() == 0; ++i) CHECK(nnh::frame());
        CHECK(nnh::assets::reload_count() == 1 && nnh::music::playing() && finished == 0);
        nnh::platform_fake::consume_stream(0, 4096);
        CHECK(nnh::frame());
        std::uint32_t logged = 0;
        const std::int16_t* log = nnh::platform_fake::stream_log(0, logged);
        CHECK(logged > 20480);
        if (logged > 20480) value = log[20480];
        CHECK(finished == 0);
    }
    nnh::shutdown();
    return value;
}

} // namespace

NNH_TEST(music_memory_reload_goes_on_at_same_sample) { // spec 035 Q10
    RELOAD_DEV_ONLY();
    CHECK(reload_music_from_memory(16000) == 0x4000 + 4480);
}

NNH_TEST(music_memory_reload_shorter_goes_to_loop_point) {
    RELOAD_DEV_ONLY();
    CHECK(reload_music_from_memory(3000) == 0x4000); // 4480 is past the new end: the loop point (0)
}

NNH_TEST(sound_reload_a_broken_file_keeps_the_old_sound) {
    RELOAD_DEV_ONLY();
    char index[64];
    start_sounds(index, sizeof index);
    {
        nnh::Sound blip = std::move(nnh::load_sound("sfx/blip").value());
        static const char kBroken[] = "RIFF....not a wave";
        const Put batch[] = {Put{"sfx/blip.wav", kBroken, sizeof kBroken - 1}};
        reload_test::send_batch(1, batch, 1);
        CHECK(nnh::frame());
        CHECK(nnh::assets::reload_count() == 0);
        CHECK(blip.duration() == 1.0f);
    }
    nnh::shutdown();
}

NNH_TEST(sound_reload_without_linear_memory_refuses_and_keeps_the_old_sound) {
    RELOAD_DEV_ONLY();
    char index[64];
    start_sounds(index, sizeof index);
    {
        nnh::Sound blip = std::move(nnh::load_sound("sfx/blip").value());
        nnh::platform_fake::set_sample_create_fails(true); // no linear memory for the new samples
        const Put batch[] = {Put{"sfx/blip.wav", g_long, g_long_size}};
        reload_test::send_batch(1, batch, 1);
        for (int i = 0; i < 5 && reload_test::records().refused == 0; ++i) CHECK(nnh::frame());
        CHECK(nnh::assets::reload_count() == 0);
        CHECK(reload_test::records().refused == 1);
        CHECK(reload_test::records().last_refused.stage == nnh::detail::remote::ReloadStage::Memory);
        CHECK(blip.duration() == 1.0f);
    }
    nnh::shutdown();
}
