#pragma once
// Shared by the read-ahead music tests (D75): a 20000-frame WAV and a looping Ogg as assets of the fake platform, which
// reads ahead without a thread when given read-ahead bytes (platform_fake::set_asset_read_ahead_bytes()).

#include <cstddef>
#include <cstdint>

namespace read_ahead_fixture {

constexpr std::size_t kAhead = 64 * 1024;
constexpr std::uint32_t kWavFrames = 20000; // 80 KB of 16-bit stereo: buffers of 16 KB, a ring of 2 x 32 KB

/// shutdown(), reset(), the assets (`negated`: the WAV's samples negated), `ahead` bytes of read-ahead, init().
void start(std::size_t ahead);
/// The WAV with its samples negated (the same size), built by start().
const std::uint8_t* negated_wav();
std::size_t wav_size();
/// One frame: streams 0 and 1 played for a 60th of a second at 32 kHz.
bool play_frame();
std::size_t audio_bytes();
/// Copies stream `index`'s log (up to `frames` stereo frames) to `out`. @return the frames copied.
std::uint32_t copy_log(int index, std::int16_t* out, std::uint32_t frames);
/// start(ahead), play `path`, `n` frames, then stream 0's log. Ends with shutdown().
std::uint32_t record(const char* path, std::size_t ahead, int n, std::int16_t* out, std::uint32_t frames);
/// record() with and without read-ahead: the same frames.
void same_samples(const char* path);

} // namespace read_ahead_fixture
