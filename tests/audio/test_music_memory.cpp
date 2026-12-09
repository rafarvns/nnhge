// Music from memory (spec 035 FR-8, AC-6, Q8, Q10): the memory source of a MusicTrack, the samples and LOOPSTART tag a
// Sound keeps, music::play/crossfade with a Sound (no file read while it plays), a reset Sound stops its music quietly,
// and a reloaded Sound goes on at the same sample. test_music.cpp runs the streamed bodies for this source too.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio/music_track.hpp"
#include "audio_test_util.hpp"
#include "mixer_fixture.hpp"
#include "nnh/assets.hpp"

using nnh::ErrorCode;
using nnh::detail::MusicTrack;
namespace music = nnh::music;
using namespace mixer_test;

namespace {

std::int16_t g_pcm[2 * 1000];
std::int16_t g_out[2 * 4096];
int g_music_finished = 0;

nnh::Subscription count_music() {
    g_music_finished = 0;
    return nnh::events::subscribe<nnh::MusicFinished>([](const nnh::MusicFinished&) { ++g_music_finished; });
}

const nnh::detail::SoundSlot& slot_of(const nnh::Sound& s) {
    return nnh::detail::audio_state().sounds[nnh::SoundAccess::slot(s)];
}

/// 1000 stereo frames: frame i holds (i, -i).
void fill_pcm() {
    for (int i = 0; i < 1000; ++i) {
        g_pcm[2 * i] = static_cast<std::int16_t>(i);
        g_pcm[2 * i + 1] = static_cast<std::int16_t>(-i);
    }
}

} // namespace

NNH_TEST(track_memory_reads_and_loops_at_loop_point) {
    fill_pcm();
    MusicTrack t;
    CHECK(t.open_memory(g_pcm, 1000, 2, 22050, 0, 300, true).ok()); // 0: the tag's 300
    CHECK(t.channels() == 2 && t.rate() == 22050 && t.length() == 1000 && t.loop_start() == 300 && t.loops());
    auto got = t.read(g_out, 1500);
    CHECK(got.ok() && got.value() == 1500);
    CHECK(g_out[0] == 0 && g_out[2 * 999] == 999 && g_out[2 * 1000] == 300 && g_out[2 * 1000 + 1] == -300);
    CHECK(g_out[2 * 1499] == 799);
    CHECK(t.open_memory(g_pcm, 1000, 2, 22050, 500, 300, false).ok()); // an option wins over the tag
    CHECK(t.loop_start() == 500);
    got = t.read(g_out, 4096);
    CHECK(got.ok() && got.value() == 1000); // no loop: the end
    CHECK(t.open_memory(g_pcm, 1000, 2, 22050, 1000, 0, true).error().code == ErrorCode::InvalidArgument);
    CHECK(t.open_memory(nullptr, 1000, 2, 22050, 0, 0, true).ok()); // no samples (no audio output): silence
    got = t.read(g_out, 10);
    CHECK(got.ok() && got.value() == 10 && g_out[0] == 0 && g_out[19] == 0);
}

NNH_TEST(track_memory_position_at) {
    fill_pcm();
    MusicTrack t;
    CHECK(t.open_memory(g_pcm, 1000, 2, 22050, 400, 0, true).ok());
    CHECK(t.position_at(999) == 999 && t.position_at(1000) == 400 && t.position_at(1700) == 500);
    CHECK(t.seek(700).ok());
    auto got = t.read(g_out, 2);
    CHECK(got.ok() && g_out[0] == 700 && g_out[2] == 701);
}

NNH_TEST(sound_keeps_loopstart_tag) {
    nnh::shutdown();
    fake::reset();
    static std::uint8_t ogg[16 * 1024];
    const std::size_t size = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", ogg, sizeof ogg);
    static constexpr char kIndex[] = "music/song.ogg\n";
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", ogg, size);
    CHECK(nnh::init());
    nnh::Sound song = load("music/song");
    CHECK(slot_of(song).loop_start == 12345 && slot_of(song).pcm != nullptr);
    CHECK(slot_of(song).pcm == fake::sample_frames(slot_of(song).sample));
    nnh::shutdown();
}

NNH_TEST(music_memory_reads_no_file) {
    Sounds s = start();
    nnh::Sound a = load("music/a");
    const int opened = fake::state().open_asset_streams;
    CHECK(music::play(a, {.loop_start = 2500}).ok());
    CHECK(fake::state().open_asset_streams == opened && music::playing());
    for (int i = 0; i < 20; ++i) {
        fake::consume_stream(0, 3000);
        frame();
        CHECK(fake::state().open_asset_streams == opened);
    }
    std::uint32_t frames = 0;
    const std::int16_t* log = fake::stream_log(0, frames);
    CHECK(log[0] == 0 && log[9999] == 9999 && log[10000] == 2500);
    nnh::shutdown();
}

NNH_TEST(music_memory_errors) {
    Sounds s = start();
    nnh::Sound a = load("music/a");
    CHECK(music::play(nnh::Sound{}).error().code == ErrorCode::InvalidArgument);
    CHECK(music::crossfade(nnh::Sound{}, 1.0f).error().code == ErrorCode::InvalidArgument);
    CHECK(music::play(a, {.loop_start = 10000}).error().code == ErrorCode::InvalidArgument);
    CHECK(!music::playing());
    CHECK(music::play(a).ok());
    CHECK(music::play(nnh::Sound{}).error().code == ErrorCode::InvalidArgument);
    CHECK(music::playing()); // an error leaves the current track playing
    nnh::shutdown();
    CHECK(music::play(a).error().code == ErrorCode::Unsupported);
}

NNH_TEST(music_memory_reset_stops_without_event) {
    Sounds s = start();
    auto sub = count_music();
    nnh::Sound a = load("music/a");
    CHECK(music::play(a, {.loop = false}).ok());
    frame();
    a.reset(); // the fake aborts if a sample is freed while something still reads it... the stream stops first
    CHECK(!music::playing() && !fake::state().streams[0].active);
    frames(3);
    CHECK(g_music_finished == 0);
    nnh::Sound b = load("music/b");
    CHECK(music::play(b).ok());
    CHECK(music::crossfade("music/a", 1.0f).ok());
    b.reset(); // the track fading out goes; the streamed one plays on
    CHECK(music::playing());
    nnh::shutdown();
}

NNH_TEST(music_memory_ducks_with_the_music_group) {
    Sounds s = start();
    nnh::Sound a = load("music/a");
    CHECK(music::play(a).ok());
    nnh::audio::duck(nnh::AudioGroup::Music, {.level = 0.5f, .attack = 0.0f});
    frame();
    CHECK(near(fake::state().streams[0].params.gain_left, 0.5f));
    nnh::shutdown();
}
