// Streamed music's decode budget (audio/stream_budget.hpp, music_fill.cpp; plan
// docs/reviews/2026-12-09-music-streaming-cost.md step 4, D74) through the fake platform: an Ogg track decodes about one
// frame of audio per frame into the one buffer it has in progress, finishes buffers whole when the queue runs low, and
// keeps MusicFinished and music::position() where they were; a read error still queues what was decoded; a WAV track
// still reads whole buffers (one read each).

#include <cmath>

#include "audio/music_slots.hpp"
#include "audio/stream_budget.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "nnh/events.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace music = nnh::music;
using nnh::detail::stream_frame_budget;
using nnh::detail::stream_low;

namespace {

constexpr std::uint32_t kSongFrames = 32000; // sweep_stereo_32k_loop.ogg: 1 s at 32 kHz, LOOPSTART=12345
constexpr std::uint32_t kWavFrames = 40000;
std::uint8_t g_ogg[16 * 1024];
std::uint8_t g_wav[64 + kWavFrames * 2];
constexpr char kIndex[] = "music/song.ogg\nmusic/long.wav\n";
int g_finished = 0;
int g_frame = 0;
int g_finished_at = -1;

void start() {
    nnh::shutdown();
    fake::reset();
    const std::size_t ogg = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", g_ogg, sizeof g_ogg);
    CHECK(ogg > 0);
    const std::size_t wav = audio_test::make_wav(g_wav, 1, 16, 8000, kWavFrames, [](std::uint32_t i) { return int(i % 30000); });
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", g_ogg, ogg);
    fake::add_asset("music/long.wav", g_wav, wav);
    CHECK(nnh::init());
    g_finished = 0;
    g_frame = 0;
    g_finished_at = -1;
}

/// One 60 Hz frame in which the platform played `played` frames of stream 0.
bool play_frame(std::uint32_t played) {
    fake::consume_stream(0, played);
    fake::advance_time(nnh::Duration{16'666'667});
    ++g_frame;
    return nnh::frame();
}

/// The frames of 32 kHz audio played during frame `n` (1-based): 32000 / 60 per frame, without drift.
std::uint32_t played_in_frame(int n) { return static_cast<std::uint32_t>(n * 32000 / 60 - (n - 1) * 32000 / 60); }

/// Frames the slot of stream 0 decoded so far: submitted plus the buffer in progress.
std::uint64_t decoded() {
    const auto& s = nnh::detail::tracks::g_slots[0];
    return s.submitted + s.filled;
}

} // namespace

NNH_TEST(stream_budget_is_a_quarter_more_than_one_frame_of_audio) {
    CHECK(stream_frame_budget(32000) == 667); // 533.3 × 1.25 = 666.7
    CHECK(stream_frame_budget(8000) == 167);
    CHECK(stream_frame_budget(44100) == 919);
    CHECK(stream_frame_budget(48000) == 1000); // exact: no rounding up
}

NNH_TEST(stream_is_low_under_one_and_a_half_buffers) {
    CHECK(stream_low(0, 4096) && stream_low(6143, 4096));
    CHECK(!stream_low(6144, 4096) && !stream_low(16384, 4096));
}

NNH_TEST(music_ogg_decodes_at_most_its_budget_per_frame) {
    start();
    CHECK(music::play("music/song").ok()); // looping: LOOPSTART=12345
    CHECK(decoded() == 3 * 4096);          // play() queues all buffers but one (load time); the frames decode the rest
    std::uint64_t played = 0;
    std::uint64_t most = 0;
    bool starved = false;
    bool position_ok = true;
    for (int n = 1; n <= 240; ++n) { // 4 s: three loops
        const std::uint64_t before = decoded();
        const std::uint32_t now = played_in_frame(n);
        const std::uint32_t queued = fake::state().streams[0].queued;
        const bool low = stream_low(queued > now ? queued - now : 0, 4096); // a loop seek's skip can get it there
        CHECK(play_frame(now));
        played += now;
        const std::uint64_t step = decoded() - before;
        if (!low) most = step > most ? step : most;
        starved = starved || fake::state().streams[0].queued == 0;
        const std::uint64_t at = played < kSongFrames ? played : 12345 + (played - kSongFrames) % (kSongFrames - 12345);
        position_ok = position_ok && std::fabs(music::position() - static_cast<float>(at) / 32000.0f) < 1e-5f;
    }
    CHECK(most > 0 && most <= 667);
    CHECK(!starved && position_ok);
    nnh::shutdown();
}

NNH_TEST(music_ogg_loop_seek_spreads_its_skip_over_frames) {
    start();
    CHECK(music::play("music/song").ok()); // looping: the loop seek resumes at a page before 12345 and skips to it
    const auto& track = nnh::detail::tracks::g_slots[0].track;
    std::uint64_t played = 0;
    std::uint64_t most_budgeted = 0; // the frames whose fill found the queue above the low mark
    std::uint64_t most = 0;
    bool starved = false;
    bool position_ok = true;
    for (int n = 1; n <= 240; ++n) { // three loops
        const std::uint64_t before = track.frames_decoded();
        const std::uint32_t now = played_in_frame(n);
        const std::uint32_t queued = fake::state().streams[0].queued;
        const bool low = stream_low(queued > now ? queued - now : 0, 4096);
        CHECK(play_frame(now));
        played += now;
        const std::uint64_t step = track.frames_decoded() - before;
        most = step > most ? step : most;
        if (!low) most_budgeted = step > most_budgeted ? step : most_budgeted;
        starved = starved || fake::state().streams[0].queued == 0;
        const std::uint64_t at = played < kSongFrames ? played : 12345 + (played - kSongFrames) % (kSongFrames - 12345);
        position_ok = position_ok && std::fabs(music::position() - static_cast<float>(at) / 32000.0f) < 1e-5f;
    }
    // Decoded per frame, a loop seek's dropped frames included: the budget plus at most one packet (1024 frames for this
    // file's long blocks), checked before each packet.
    CHECK(most_budgeted > 0 && most_budgeted <= 667 + 1024);
    // This file's loop seek decodes two pages (about 12 200 frames) before the loop point: more than the budget's quarter
    // of headroom covers, so the queue reaches the low mark and the rest is finished whole (D74). Decoded all at once
    // it was 12 864 frames in one frame; spread, at most one buffer and the rest of the skip.
    CHECK(most <= 4096 + 2048);
    CHECK(track.frames_decoded() > decoded()); // the loop seeks decoded frames they dropped
    CHECK(!starved && position_ok);
    nnh::shutdown();
}

NNH_TEST(music_ogg_play_and_crossfade_queue_all_buffers_but_one) {
    start();
    CHECK(music::play("music/song").ok());
    const auto& s = nnh::detail::tracks::g_slots[0];
    CHECK(fake::state().streams[0].queued == 3 * 4096 && s.filled == 0 && s.buffer == nullptr); // nothing in progress
    std::uint64_t most = 0;
    bool low = false;
    for (int n = 1; n <= 30; ++n) { // before the first loop: the frames' budget keeps up without a low queue
        const std::uint32_t now = played_in_frame(n);
        low = low || stream_low(fake::state().streams[0].queued - now, 4096);
        const std::uint64_t before = decoded();
        CHECK(play_frame(now));
        most = decoded() - before > most ? decoded() - before : most;
    }
    CHECK(!low && most <= 667);
    CHECK(music::crossfade("music/song", 0.5f).ok()); // the new track in slot 1
    CHECK(fake::state().streams[1].queued == 3 * 4096);
    for (int n = 31; n <= 55; ++n) { // before slot 1's decoder reaches its loop (the queue runs ~22 frames ahead)
        const std::uint32_t now = played_in_frame(n);
        if (fake::state().streams[1].active) low = low || stream_low(fake::state().streams[1].queued - now, 4096);
        fake::consume_stream(1, now);
        CHECK(play_frame(now));
    }
    CHECK(!low);
    nnh::shutdown();
}

NNH_TEST(music_ogg_finishes_whole_buffers_when_the_queue_runs_low) {
    start();
    CHECK(music::play("music/song").ok());
    CHECK(play_frame(1000)); // play() queued two buffers: the third is in progress
    CHECK(nnh::detail::tracks::g_slots[0].filled > 0);
    CHECK(play_frame(6000)); // a stall: 1192 frames left queued, under 1.5 buffers
    CHECK(fake::state().streams[0].queued >= 6144);
    CHECK(nnh::detail::tracks::g_slots[0].filled == 0); // the buffer was finished and queued
    nnh::shutdown();
}

NNH_TEST(music_finished_lands_on_the_frame_its_last_sample_plays) {
    start();
    auto sub = nnh::events::subscribe<nnh::MusicFinished>([](const nnh::MusicFinished&) {
        ++g_finished;
        g_finished_at = g_frame;
    });
    CHECK(music::play("music/song", {.loop = false}).ok());
    for (int n = 1; n <= 70 && g_finished == 0; ++n) CHECK(play_frame(played_in_frame(n)));
    // 32000 frames played by frame 60, which publishes and delivers MusicFinished (the frame whole-buffer filling gave).
    CHECK(g_finished == 1 && g_finished_at == 60);
    nnh::shutdown();
}

NNH_TEST(music_read_error_still_queues_the_frames_decoded_before_it) {
    start();
    static std::uint8_t mono[64 * 1024];
    const std::size_t size = audio_test::load_fixture("sweep_mono_22k.ogg", mono, sizeof mono);
    CHECK(size > 16 * 1024); // more than the decoder's input window: it reads again while playing
    fake::replace_asset("music/song.ogg", mono, size);
    CHECK(music::play("music/song", {.loop = false}).ok());
    static const std::uint8_t junk[64] = {};
    fake::replace_asset("music/song.ogg", junk, sizeof junk); // the next read fails
    const auto& s = nnh::detail::tracks::g_slots[0];
    for (int n = 0; n < 1200 && !s.finishing; ++n) { // 16 s of audio
        const std::uint64_t submitted = s.submitted;
        const std::uint32_t in_progress = s.filled;
        CHECK(play_frame(368)); // 22050 / 60
        if (s.finishing) CHECK(in_progress > 0 && s.submitted >= submitted + in_progress && s.filled == 0);
    }
    CHECK(s.finishing);
    nnh::shutdown();
}

NNH_TEST(music_wav_reads_whole_buffers_without_a_budget) {
    start();
    CHECK(music::play("music/long").ok()); // 8 kHz: a budget would be 167 frames per frame
    CHECK(play_frame(4096));
    const std::uint64_t before = decoded();
    CHECK(play_frame(4096));
    CHECK(decoded() - before == 4096 && nnh::detail::tracks::g_slots[0].filled == 0);
    nnh::shutdown();
}
