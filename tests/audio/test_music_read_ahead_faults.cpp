// Streamed music when the read-ahead (D75) can't help or goes wrong: the hint declined, no memory for it, a failed
// read-ahead read, wrong bytes found by the byte check (music::set_read_ahead_check()). The music plays the same samples
// in each case; the fake platform's controls stand in for the 3DS's thread.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "nnh/audio.hpp"
#include "nnh/build.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform_fake.hpp"
#include "read_ahead_fixture.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;
using namespace read_ahead_fixture;

namespace {

/// The heap bytes `path` takes to play without read-ahead (what the fake's region gives out).
std::size_t playing_bytes(const char* path) {
    start(0);
    const std::size_t idle = fake::region_used(nnh::MemRegion::Heap);
    CHECK(music::play(path).ok());
    const std::size_t used = fake::region_used(nnh::MemRegion::Heap) - idle;
    nnh::shutdown();
    return used;
}

/// Streams the WAV 200 frames after `setup` and compares stream 0 with a run without read-ahead.
template <typename Setup> music::StreamStats same_samples_after(Setup setup) {
    static std::int16_t plain[2 * 128 * 1024];
    static std::int16_t ahead[2 * 128 * 1024];
    const std::uint32_t a = record("music/tune", 0, 200, plain, 128 * 1024);
    start(kAhead);
    setup();
    CHECK(music::play("music/tune").ok());
    for (int i = 0; i < 200; ++i) CHECK(play_frame());
    const music::StreamStats stats = music::stream_stats();
    const std::uint32_t b = copy_log(0, ahead, 128 * 1024);
    nnh::shutdown();
    CHECK(a > 100 * 533 && a == b);
    CHECK(std::memcmp(plain, ahead, static_cast<std::size_t>(a) * 2 * sizeof(std::int16_t)) == 0);
    return stats;
}

} // namespace

NNH_TEST(music_read_ahead_declined_frees_its_memory_at_once) {
    const std::size_t without = playing_bytes("music/tune");
    start(kAhead);
    fake::set_read_ahead_declines(true);
    const std::size_t idle = fake::region_used(nnh::MemRegion::Heap);
    CHECK(music::play("music/tune").ok());
    CHECK(fake::state().read_ahead_streams == 0);
    CHECK(fake::region_used(nnh::MemRegion::Heap) - idle == without); // no read-ahead memory kept
    nnh::shutdown();
    const music::StreamStats s = same_samples_after([] { fake::set_read_ahead_declines(true); });
    CHECK(s.ahead_hits == 0 && s.ahead_misses == 0 && s.ahead_waits == 0);
}

NNH_TEST(music_without_memory_for_read_ahead_plays_without_it) {
    const std::size_t without = playing_bytes("music/tune");
    start(kAhead);
    fake::set_region_capacity(nnh::MemRegion::Heap, fake::region_used(nnh::MemRegion::Heap) + without + 64);
    CHECK(music::play("music/tune").ok()); // the track's memory fits, its read-ahead doesn't
    CHECK(fake::state().read_ahead_streams == 0);
    for (int i = 0; i < 20; ++i) CHECK(play_frame());
    CHECK(music::playing());
    CHECK(music::stream_stats().ahead_hits == 0);
    nnh::shutdown();
}

NNH_TEST(music_read_ahead_fill_error_reads_the_file_once) {
    const music::StreamStats s = same_samples_after([] { fake::fail_next_read_ahead_fills(1); });
    CHECK(s.ahead_misses == 1); // the read the failed fill was for, then the ring goes on after it
    CHECK(s.ahead_hits > 10);
}

NNH_TEST(music_read_ahead_check_compares_every_hit) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    const music::StreamStats s = same_samples_after([] { music::set_read_ahead_check(true); });
    CHECK(s.ahead_hits > 10);
    CHECK(s.ahead_checked == s.ahead_hits);
    CHECK(s.ahead_mismatches == 0);
}

NNH_TEST(music_read_ahead_check_finds_wrong_bytes) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    start(kAhead);
    music::set_read_ahead_check(true);
    fake::corrupt_next_read_ahead_fills(1);
    CHECK(music::play("music/tune").ok()); // its first buffer comes from the corrupted chunk
    for (int i = 0; i < 20; ++i) CHECK(play_frame());
    CHECK(music::stream_stats().ahead_mismatches == 1);
    nnh::shutdown();
}

NNH_TEST(music_read_ahead_check_is_off_by_default) {
    start(kAhead);
    CHECK(music::play("music/tune").ok());
    for (int i = 0; i < 20; ++i) CHECK(play_frame());
    CHECK(music::stream_stats().ahead_hits > 0 && music::stream_stats().ahead_checked == 0);
    nnh::shutdown();
}
