#include "read_ahead_fixture.hpp"

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;

namespace read_ahead_fixture {
namespace {

std::uint8_t g_wav[44 + kWavFrames * 4];
std::uint8_t g_negated[44 + kWavFrames * 4];
std::size_t g_wav_size = 0;
std::uint8_t g_ogg[16 * 1024];
std::size_t g_ogg_size = 0;
constexpr char kIndex[] = "music/song.ogg\nmusic/tune.wav\n";

int sample(std::uint32_t i) { return static_cast<int>((i * 37u) % 30000u) - 15000; }

} // namespace

void start(std::size_t ahead) {
    nnh::shutdown();
    fake::reset();
    g_wav_size = audio_test::make_wav(g_wav, 2, 16, 32000, kWavFrames, sample);
    audio_test::make_wav(g_negated, 2, 16, 32000, kWavFrames, [](std::uint32_t i) { return -sample(i); });
    g_ogg_size = audio_test::load_fixture("sweep_stereo_32k_loop.ogg", g_ogg, sizeof g_ogg); // 1 s, LOOPSTART=12345
    CHECK(g_ogg_size > 0);
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("music/song.ogg", g_ogg, g_ogg_size);
    fake::add_asset("music/tune.wav", g_wav, g_wav_size);
    fake::set_asset_read_ahead_bytes(ahead);
    CHECK(nnh::init());
}

const std::uint8_t* negated_wav() { return g_negated; }
std::size_t wav_size() { return g_wav_size; }

bool play_frame() {
    for (int i = 0; i < 2; ++i) {
        if (fake::state().streams[i].active) fake::consume_stream(i, 533); // 32 kHz at 60 Hz
    }
    fake::advance_time(nnh::Duration{16'666'667});
    return nnh::frame();
}

std::size_t audio_bytes() { return nnh::mem::tag_stats(nnh::detail::audio_memory_tag()).bytes; }

std::uint32_t copy_log(int index, std::int16_t* out, std::uint32_t frames) {
    std::uint32_t logged = 0;
    const std::int16_t* log = fake::stream_log(index, logged);
    const std::uint32_t count = logged < frames ? logged : frames;
    std::memcpy(out, log, static_cast<std::size_t>(count) * 2 * sizeof(std::int16_t));
    return count;
}

std::uint32_t record(const char* path, std::size_t ahead, int n, std::int16_t* out, std::uint32_t frames) {
    start(ahead);
    CHECK(nnh::music::play(path).ok());
    for (int i = 0; i < n; ++i) CHECK(play_frame());
    const std::uint32_t count = copy_log(0, out, frames);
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

} // namespace read_ahead_fixture
