// Streamed music on a platform that reads ahead (D75): core gives the stream memory of the `audio` tag after the track
// opens, with where it reads next and its loop's file range, and frees it after closing the stream; the samples are the
// same as without it; a looping track reads nothing from the file itself, loops included. The fake platform reads ahead
// without a thread (platform_fake::set_asset_read_ahead_bytes()): its ring is filled right after each read.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "nnh/audio.hpp"
#include "nnh/build.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform/assets.hpp"
#include "nnh/platform_fake.hpp"
#include "read_ahead_fixture.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;
using namespace read_ahead_fixture;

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
    fake::replace_asset("music/tune.wav", negated_wav(), wav_size()); // the fake's ring is dropped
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

namespace {

/// play the WAV, 5 frames, the file swapped for `bytes` (null: kept) and reopened as hot reload does, 60 frames.
/// @return stream 0's log; `at_reopen` = what it held at the reopen.
std::uint32_t reload_run(std::size_t ahead, const std::uint8_t* bytes, std::int16_t* out, std::uint32_t& at_reopen) {
    start(ahead);
    CHECK(music::play("music/tune").ok());
    for (int i = 0; i < 5; ++i) CHECK(play_frame());
    if (bytes != nullptr) fake::replace_asset("music/tune.wav", bytes, wav_size());
    nnh::detail::music_reload_reopen(0, "music/tune.wav");
    fake::stream_log(0, at_reopen);
    for (int i = 0; i < 60; ++i) CHECK(play_frame());
    const std::uint32_t n = copy_log(0, out, 64 * 1024);
    nnh::shutdown();
    return n;
}

} // namespace

NNH_TEST(music_reloaded_file_with_other_bytes_reads_them_ahead) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    static std::int16_t kept[2 * 64 * 1024];
    static std::int16_t plain[2 * 64 * 1024];
    static std::int16_t ahead[2 * 64 * 1024];
    std::uint32_t at_kept = 0, at_plain = 0, at_ahead = 0;
    const std::uint32_t k = reload_run(0, nullptr, kept, at_kept);
    const std::uint32_t a = reload_run(0, negated_wav(), plain, at_plain);
    const std::uint32_t b = reload_run(kAhead, negated_wav(), ahead, at_ahead);
    CHECK(a == b && at_plain == at_ahead && a > at_plain + 533);
    CHECK(std::memcmp(plain, ahead, static_cast<std::size_t>(a) * 2 * sizeof(std::int16_t)) == 0);
    // The new file's samples are what plays after the reopen (not the old ones a stale ring would hold).
    CHECK(k == a && std::memcmp(kept + 2 * a - 2 * 533, plain + 2 * a - 2 * 533, 2 * 533 * sizeof(std::int16_t)) != 0);
}

NNH_TEST(music_crossfade_plays_the_same_samples_with_read_ahead) {
    static std::int16_t logs[2][2][2 * 64 * 1024];
    std::uint32_t counts[2][2] = {};
    for (int run = 0; run < 2; ++run) {
        start(run == 0 ? 0 : kAhead);
        CHECK(music::play("music/song").ok());
        for (int i = 0; i < 20; ++i) CHECK(play_frame());
        CHECK(music::crossfade("music/tune", 1.0f).ok()); // both streams read (ahead) at once
        for (int i = 0; i < 90; ++i) CHECK(play_frame());
        for (int s = 0; s < 2; ++s) counts[run][s] = copy_log(s, logs[run][s], 64 * 1024);
        nnh::shutdown();
    }
    for (int s = 0; s < 2; ++s) {
        CHECK(counts[0][s] > 20 * 533 && counts[0][s] == counts[1][s]);
        CHECK(std::memcmp(logs[0][s], logs[1][s], static_cast<std::size_t>(counts[0][s]) * 2 * sizeof(std::int16_t)) == 0);
    }
}
