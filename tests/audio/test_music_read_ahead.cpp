// Streamed music on a platform that reads ahead (D75): core gives the stream memory of the `audio` tag after the track
// opens, with where it reads next and its loop's file range, and frees it after closing the stream; the samples are the
// same as without it; a looping track reads nothing from the file itself, loops included. The fake platform reads ahead
// without a thread (platform_fake::set_asset_read_ahead_bytes()): its ring is filled right after each read.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "nnh/build.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform/assets.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;

namespace {

constexpr std::size_t kAhead = 64 * 1024;
constexpr std::uint32_t kWavFrames = 20000; // 80 KB of 16-bit stereo: buffers of 16 KB, a ring of 2 x 32 KB
std::uint8_t g_wav[44 + kWavFrames * 4];
std::size_t g_wav_size = 0;
std::uint8_t g_ogg[16 * 1024];
std::size_t g_ogg_size = 0;
constexpr char kIndex[] = "music/song.ogg\nmusic/tune.wav\n";

void start(std::size_t ahead) {
    nnh::shutdown();
    fake::reset();
    g_wav_size = audio_test::make_wav(g_wav, 2, 16, 32000, kWavFrames,
                                      [](std::uint32_t i) { return static_cast<int>((i * 37u) % 30000u) - 15000; });
    g_ogg_size = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", g_ogg, sizeof g_ogg); // 1 s, LOOPSTART=12345
    CHECK(g_ogg_size > 0);
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", g_ogg, g_ogg_size);
    fake::add_asset("music/tune.wav", g_wav, g_wav_size);
    fake::set_asset_read_ahead_bytes(ahead);
    CHECK(nnh::init());
}

bool play_frame() {
    if (fake::state().streams[0].active) fake::consume_stream(0, 533); // 32 kHz at 60 Hz
    fake::advance_time(nnh::Duration{16'666'667});
    return nnh::frame();
}

std::size_t audio_bytes() { return nnh::mem::tag_stats(nnh::detail::audio_memory_tag()).bytes; }

/// The first `frames` frames stream 0 received while `path` played `n` frames (`ahead` bytes of read-ahead).
std::uint32_t record(const char* path, std::size_t ahead, int n, std::int16_t* out, std::uint32_t frames) {
    start(ahead);
    CHECK(music::play(path).ok());
    for (int i = 0; i < n; ++i) CHECK(play_frame());
    std::uint32_t logged = 0;
    const std::int16_t* log = fake::stream_log(0, logged);
    const std::uint32_t count = logged < frames ? logged : frames;
    std::memcpy(out, log, static_cast<std::size_t>(count) * 2 * sizeof(std::int16_t));
    nnh::shutdown();
    return count;
}

void same_samples(const char* path) {
    static std::int16_t plain[2 * 200 * 1024];
    static std::int16_t ahead[2 * 200 * 1024];
    const std::uint32_t a = record(path, 0, 200, plain, 200 * 1024);
    const std::uint32_t b = record(path, kAhead, 200, ahead, 200 * 1024);
    CHECK(a > 100 * 533); // several loops of both tracks
    CHECK(a == b);
    CHECK(std::memcmp(plain, ahead, static_cast<std::size_t>(a) * 2 * sizeof(std::int16_t)) == 0);
}

} // namespace

NNH_TEST(music_asks_no_read_ahead_where_the_platform_wants_none) {
    start(0);
    const std::size_t idle = audio_bytes();
    CHECK(music::play("music/tune").ok());
    CHECK(fake::state().read_ahead_streams == 0);
    for (int i = 0; i < 10; ++i) CHECK(play_frame());
    const music::StreamStats s = music::stream_stats();
    CHECK(s.ahead_hits == 0 && s.ahead_misses == 0 && s.ahead_waits == 0 && s.slowest_miss_ns == 0);
    music::stop();
    CHECK(audio_bytes() == idle);
    nnh::shutdown();
}

NNH_TEST(music_streamed_track_reads_ahead_in_audio_memory_until_it_stops) {
    start(kAhead);
    const std::size_t idle = audio_bytes();
    CHECK(music::play("music/tune").ok());
    CHECK(fake::state().read_ahead_streams == 1);
    CHECK(audio_bytes() >= idle + kAhead);
    for (int i = 0; i < 20; ++i) CHECK(play_frame());
    CHECK(nnh::platform::asset_read_ahead_counts().hits > 0);
    music::stop();
    CHECK(fake::state().read_ahead_streams == 0 && fake::state().open_asset_streams == 0);
    CHECK(audio_bytes() == idle);
    nnh::shutdown();
}

NNH_TEST(music_read_ahead_ends_with_the_engine) {
    start(kAhead);
    const std::size_t idle = audio_bytes();
    CHECK(music::play("music/song").ok());
    CHECK(music::crossfade("music/tune", 0.5f).ok()); // two streams reading ahead
    CHECK(fake::state().read_ahead_streams == 2);
    CHECK(play_frame());
    nnh::shutdown();
    CHECK(fake::state().read_ahead_streams == 0 && fake::state().open_asset_streams == 0);
    CHECK(audio_bytes() <= idle); // the tag is back to idle (the leak report would say otherwise)
}

NNH_TEST(music_preloaded_track_reads_nothing_ahead) {
    start(kAhead);
    CHECK(music::play("music/tune", {.preload = true}).ok());
    CHECK(fake::state().read_ahead_streams == 0 && fake::state().open_asset_streams == 0);
    nnh::shutdown();
}

NNH_TEST(music_read_ahead_plays_the_same_wav_samples) { same_samples("music/tune"); }

NNH_TEST(music_read_ahead_plays_the_same_ogg_samples) { same_samples("music/song"); }

NNH_TEST(music_looping_wav_reads_nothing_itself) {
    start(kAhead);
    CHECK(music::play("music/tune").ok()); // 20000 frames: a loop every ~37 frames
    CHECK(play_frame());
    music::reset_stream_stats();
    for (int i = 0; i < 200; ++i) CHECK(play_frame());
    const music::StreamStats s = music::stream_stats();
    CHECK(s.ahead_hits > 30);
    CHECK(s.ahead_misses == 0); // the loop's reads too: the ring wraps at the data's end
    nnh::shutdown();
}

NNH_TEST(music_looping_ogg_reads_nothing_itself) {
    start(kAhead);
    CHECK(music::play("music/song").ok()); // 1 s, LOOPSTART=12345: a loop every ~37 frames after the first
    CHECK(play_frame());
    music::reset_stream_stats();
    for (int i = 0; i < 200; ++i) CHECK(play_frame());
    const music::StreamStats s = music::stream_stats();
    CHECK(s.ahead_hits > 3);
    CHECK(s.ahead_misses == 0); // the loop seek reads from its prepared page: in the ring already
    nnh::shutdown();
}

NNH_TEST(music_read_ahead_starts_where_the_track_reads_first) {
    start(kAhead);
    CHECK(music::play("music/tune").ok()); // the ring starts at the data: play()'s four buffers are copies
    const music::StreamStats s = music::stream_stats();
    CHECK(s.ahead_misses == 0);
    CHECK(s.ahead_hits == 4);
    nnh::shutdown();
}

NNH_TEST(music_read_ahead_counts_a_miss_and_its_time) {
    start(kAhead);
    CHECK(music::play("music/tune").ok());
    music::reset_stream_stats();
    fake::replace_asset("music/tune.wav", g_wav, g_wav_size); // the same bytes; the fake's ring is dropped
    fake::set_time_step_per_read(1000);                       // each clock read: 1 us later
    for (int i = 0; i < 10; ++i) CHECK(play_frame());          // a buffer is read about every 8 frames
    const music::StreamStats s = music::stream_stats();
    CHECK(s.ahead_misses == 1);
    CHECK(s.slowest_miss_ns == 1000); // the clock read before it and the one after
    nnh::shutdown();
}

NNH_TEST(music_reloaded_file_reads_ahead_in_the_same_memory) {
    if constexpr (!nnh::build::kDevToolsEnabled) return; // hot reload: Debug and Development builds
    start(kAhead);
    CHECK(music::play("music/tune").ok());
    CHECK(play_frame());
    const std::size_t playing = audio_bytes();
    nnh::detail::music_reload_reopen(0, "music/tune.wav"); // spec 031's commit: the same file reopened
    CHECK(fake::state().read_ahead_streams == 1 && fake::state().open_asset_streams == 1);
    CHECK(audio_bytes() == playing);
    for (int i = 0; i < 10; ++i) CHECK(play_frame());
    CHECK(music::playing());
    nnh::shutdown();
}
