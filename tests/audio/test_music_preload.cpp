// A preloaded music track (music::Options::preload, experimental; option F of
// docs/reviews/2026-12-09-music-streaming-cost.md): the whole file read into memory at play(), its asset closed, the
// same samples as streaming it, the memory freed with the track.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio/ogg_reader.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;

namespace {

std::uint8_t g_ogg[16 * 1024];
std::size_t g_ogg_size = 0;
constexpr char kIndex[] = "music/song.ogg\n";
std::int16_t g_streamed[2 * 3 * 4096]; // what play() queues: all buffers but one

void start() {
    nnh::shutdown();
    fake::reset();
    g_ogg_size = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", g_ogg, sizeof g_ogg);
    CHECK(g_ogg_size > 0);
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", g_ogg, g_ogg_size);
    CHECK(nnh::init());
}

} // namespace

NNH_TEST(music_preloaded_track_reads_no_file_while_it_plays) {
    start();
    CHECK(music::play("music/song").ok());
    std::uint32_t frames = 0;
    std::memcpy(g_streamed, fake::stream_log(0, frames), sizeof g_streamed);
    CHECK(frames == 3 * 4096);
    nnh::MemTag& tag = nnh::detail::audio_memory_tag();
    music::stop();
    const std::size_t idle = nnh::mem::tag_stats(tag).bytes;
    CHECK(music::play("music/song", {.preload = true}).ok());
    CHECK(fake::state().open_asset_streams == 0); // read whole, then closed
    CHECK(nnh::mem::tag_stats(tag).bytes == idle + nnh::detail::OggDecoder::kDefaultArenaBytes + g_ogg_size);
    const std::int16_t* log = fake::stream_log(0, frames);
    CHECK(frames == 3 * 4096 && std::memcmp(log, g_streamed, sizeof g_streamed) == 0); // the same samples
    music::stop();
    CHECK(nnh::mem::tag_stats(tag).bytes == idle);
    nnh::shutdown();
}

NNH_TEST(music_preloaded_track_plays_on_across_its_loop) {
    start();
    CHECK(music::play("music/song", {.preload = true}).ok());
    for (int n = 0; n < 100; ++n) { // ~1.7 s of a 1 s track: past its loop point
        fake::consume_stream(0, 534);
        fake::advance_time(nnh::Duration{16'666'667});
        CHECK(nnh::frame());
        CHECK(fake::state().streams[0].queued > 0);
    }
    CHECK(music::playing() && fake::state().open_asset_streams == 0);
    nnh::shutdown();
}
