// A music slot's buffer in progress (audio/music_fill.cpp, D74) across what can happen to it: a crossfade while both
// slots hold one, a third crossfade that stops a stream with its buffer still handed out, a pause, a stop, a new play;
// and a preloaded track that can't be read or has no memory (play() fails, the current track plays on). The stream's
// log must always equal one uninterrupted decode of the track.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio/music_slots.hpp"
#include "audio/music_track.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;
using nnh::detail::MusicTrack;
using nnh::detail::tracks::g_slots;

namespace {

std::uint8_t g_ogg[16 * 1024];
std::size_t g_ogg_size = 0;
constexpr char kIndex[] = "music/song.ogg\n";
std::int16_t g_reference[2 * 60000]; // the looping track decoded in one go: 60000 frames

struct Bytes {
    const std::uint8_t* data;
    std::size_t size;
};

std::size_t read_bytes(void* context, std::uint64_t offset, void* out, std::size_t n) {
    const auto* b = static_cast<const Bytes*>(context);
    if (offset >= b->size) return 0;
    const std::size_t k = n < b->size - offset ? n : static_cast<std::size_t>(b->size - offset);
    std::memcpy(out, b->data + offset, k);
    return k;
}

void start() {
    nnh::shutdown();
    fake::reset();
    g_ogg_size = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", g_ogg, sizeof g_ogg);
    CHECK(g_ogg_size > 0);
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", g_ogg, g_ogg_size);
    CHECK(nnh::init());
    static MusicTrack reference;
    alignas(16) static unsigned char arena[nnh::detail::OggDecoder::kDefaultArenaBytes];
    static Bytes bytes;
    bytes = {g_ogg, g_ogg_size};
    CHECK(reference.open({&bytes, g_ogg_size, read_bytes}, true, arena, sizeof arena, 0, true).ok());
    CHECK(reference.read(g_reference, 60000).ok());
    reference.close();
}

/// One frame in which each active stream played `played` frames.
bool play_frame(std::uint32_t played) {
    for (int i = 0; i < 2; ++i) {
        if (fake::state().streams[i].active) fake::consume_stream(i, played);
    }
    fake::advance_time(nnh::Duration{16'666'667});
    return nnh::frame();
}

/// Whether stream `i`'s log (since its start) is the track from its first frame.
bool log_is_the_track(int i) {
    std::uint32_t frames = 0;
    const std::int16_t* log = fake::stream_log(i, frames);
    return log != nullptr && frames > 0 && frames <= 60000 &&
           std::memcmp(log, g_reference, static_cast<std::size_t>(frames) * 2 * sizeof(std::int16_t)) == 0;
}

} // namespace

NNH_TEST(music_crossfades_with_buffers_in_progress_start_clean) {
    start();
    CHECK(music::play("music/song").ok()); // slot 0
    CHECK(play_frame(1000));
    CHECK(g_slots[0].filled > 0);
    CHECK(music::crossfade("music/song", 1.0f).ok()); // slot 1
    CHECK(play_frame(1000));
    CHECK(g_slots[0].filled > 0 && g_slots[1].filled > 0); // both hold a buffer in progress
    CHECK(music::crossfade("music/song", 1.0f).ok()); // slot 0 again: its stream stopped with the buffer handed out
    CHECK(g_slots[0].filled == 0 && g_slots[0].buffer == nullptr);
    CHECK(fake::state().streams[0].queued == 3 * 4096 && log_is_the_track(0));
    for (int n = 0; n < 90; ++n) CHECK(play_frame(533)); // slot 1 fades out (1 s) with its buffer in progress
    CHECK(!fake::state().streams[1].active && g_slots[1].buffer == nullptr && g_slots[1].filled == 0);
    CHECK(log_is_the_track(0)); // no frame lost or repeated over the loop
    nnh::shutdown();
}

NNH_TEST(music_pause_and_stop_with_a_buffer_in_progress) {
    start();
    CHECK(music::play("music/song").ok());
    CHECK(play_frame(1000));
    CHECK(g_slots[0].filled > 0);
    music::set_paused(true);
    for (int n = 0; n < 20; ++n) CHECK(play_frame(0)); // paused: nothing plays, the queue tops up
    music::set_paused(false);
    for (int n = 0; n < 60; ++n) CHECK(play_frame(533));
    CHECK(log_is_the_track(0));
    for (int n = 0; n < 5 && g_slots[0].filled == 0; ++n) CHECK(play_frame(533));
    CHECK(g_slots[0].filled > 0);
    music::stop();
    CHECK(!g_slots[0].active && g_slots[0].buffer == nullptr && g_slots[0].filled == 0);
    CHECK(music::play("music/song").ok());
    CHECK(log_is_the_track(0) && fake::state().streams[0].queued == 3 * 4096);
    for (int n = 0; n < 60; ++n) CHECK(play_frame(533));
    CHECK(log_is_the_track(0));
    nnh::shutdown();
}

NNH_TEST(music_preload_without_memory_fails_and_the_track_plays_on) {
    start();
    CHECK(music::play("music/song").ok());
    nnh::MemTag& tag = nnh::detail::audio_memory_tag();
    const std::size_t playing = nnh::mem::tag_stats(tag).bytes;
    // Room for the new track's decoder, not for its file.
    fake::set_region_capacity(nnh::MemRegion::Heap,
                              fake::region_used(nnh::MemRegion::Heap) + nnh::detail::OggDecoder::kDefaultArenaBytes + 64);
    auto r = music::play("music/song", {.preload = true});
    CHECK(!r.ok() && r.error().code == nnh::ErrorCode::OutOfMemory);
    CHECK(music::playing() && g_slots[0].active && nnh::mem::tag_stats(tag).bytes == playing);
    CHECK(fake::state().open_asset_streams == 1); // the playing track's only
    for (int n = 0; n < 30; ++n) CHECK(play_frame(533));
    CHECK(log_is_the_track(0));
    nnh::shutdown();
}

NNH_TEST(music_preload_that_cannot_read_fails_and_the_track_plays_on) {
    start();
    CHECK(music::play("music/song").ok());
    nnh::MemTag& tag = nnh::detail::audio_memory_tag();
    const std::size_t playing = nnh::mem::tag_stats(tag).bytes;
    fake::fail_next_asset_reads(1);
    auto r = music::play("music/song", {.preload = true});
    CHECK(!r.ok() && r.error().code == nnh::ErrorCode::IoError);
    CHECK(music::playing() && g_slots[0].active && nnh::mem::tag_stats(tag).bytes == playing);
    CHECK(fake::state().open_asset_streams == 1);
    for (int n = 0; n < 30; ++n) CHECK(play_frame(533));
    CHECK(log_is_the_track(0));
    nnh::shutdown();
}
