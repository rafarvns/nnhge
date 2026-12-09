// music::stream_stats() (D74, experimental): what the frame loop's streaming of a compressed track did — buffers it
// finished whole because the queue was low, the most frames one slot decoded in a frame, the fewest frames the platform
// had queued when the frame loop topped a track up. The audio bench prints them to tell, on the console, whether a slow
// decode was the low-queue rule or something else.

#include <cstring>

#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;

namespace {

std::uint8_t g_ogg[16 * 1024];
std::size_t g_ogg_size = 0;
constexpr char kIndex[] = "music/song.ogg\n";

void start() {
    nnh::shutdown();
    fake::reset();
    g_ogg_size = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", g_ogg, sizeof g_ogg);
    CHECK(g_ogg_size > 0);
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", g_ogg, g_ogg_size);
    CHECK(nnh::init());
}

bool play_frame(std::uint32_t played) {
    if (fake::state().streams[0].active) fake::consume_stream(0, played);
    fake::advance_time(nnh::Duration{16'666'667});
    return nnh::frame();
}

} // namespace

NNH_TEST(music_stream_stats_start_empty) {
    start();
    const music::StreamStats s = music::stream_stats();
    CHECK(s.whole_fills == 0 && s.most_in_a_frame == 0 && s.least_queued == music::kNoStreamQueued);
    nnh::shutdown();
}

NNH_TEST(music_stream_stats_of_a_steady_track_show_no_whole_fill) {
    start();
    CHECK(music::play("music/song").ok());
    for (int n = 0; n < 30; ++n) CHECK(play_frame(533)); // 32 kHz at 60 Hz
    const music::StreamStats s = music::stream_stats();
    CHECK(s.whole_fills == 0);
    CHECK(s.most_in_a_frame > 0 && s.most_in_a_frame <= 667); // the frame's budget at 32 kHz
    CHECK(s.least_queued >= 6144 && s.least_queued <= 3 * 4096);
    nnh::shutdown();
}

NNH_TEST(music_stream_stats_count_whole_fills_of_a_low_queue) {
    start();
    CHECK(music::play("music/song").ok());
    CHECK(play_frame(1000));
    CHECK(music::stream_stats().whole_fills == 0);
    CHECK(play_frame(6000)); // 3 x 4096 queued, 7000 played: under one and a half buffers
    const music::StreamStats s = music::stream_stats();
    CHECK(s.whole_fills >= 1);
    CHECK(s.least_queued < 6144);
    CHECK(s.most_in_a_frame > 667);
    nnh::shutdown();
}

NNH_TEST(music_stream_stats_add_up_a_frame_s_fills) {
    start();
    CHECK(music::play("music/song").ok());
    CHECK(play_frame(1000));
    CHECK(play_frame(10000)); // 1288 queued: the buffer in progress finished, then a whole one, in the same frame
    const music::StreamStats s = music::stream_stats();
    CHECK(s.whole_fills >= 2);
    CHECK(s.most_in_a_frame > 4096); // the frame's two fills together
    nnh::shutdown();
}

NNH_TEST(music_stream_stats_reset_and_shutdown_forget_them) {
    start();
    CHECK(music::play("music/song").ok());
    CHECK(play_frame(1000));
    CHECK(play_frame(6000));
    CHECK(music::stream_stats().whole_fills >= 1);
    music::reset_stream_stats();
    music::StreamStats s = music::stream_stats();
    CHECK(s.whole_fills == 0 && s.most_in_a_frame == 0 && s.least_queued == music::kNoStreamQueued);
    CHECK(play_frame(6000));
    CHECK(music::stream_stats().whole_fills >= 1);
    nnh::shutdown();
    s = music::stream_stats();
    CHECK(s.whole_fills == 0 && s.most_in_a_frame == 0 && s.least_queued == music::kNoStreamQueued);
}
