#pragma once
// How much a streamed music track decodes per frame (plan docs/reviews/2026-12-09-music-streaming-cost.md, step 4;
// decision D74): a compressed track decodes a little more than one 60 Hz frame of audio each frame into the one buffer
// it has in progress, instead of a whole buffer (~13 ms of Ogg decoding on an Old 3DS) in one frame; when the
// platform's queue runs low it finishes buffers whole, since a gap in the music is worse than a slow frame. Pure; unit
// tested in tests/audio/test_music_budget.cpp, used by music_slots.cpp's fill().

#include <cstdint>

namespace nnh::detail {

/// Frames a compressed track at `rate` decodes per frame while its queue isn't low: ceil(rate / 60 × 1.25), so that it
/// keeps ahead of playback with a quarter to spare (32 kHz: 667).
constexpr std::uint32_t stream_frame_budget(std::uint32_t rate) {
    return static_cast<std::uint32_t>((std::uint64_t{rate} * 5 + 239) / 240);
}

/// True when fewer than one and a half buffers of `capacity` frames are queued: finish buffers whole.
constexpr bool stream_low(std::uint32_t queued, std::uint32_t capacity) {
    return std::uint64_t{queued} * 2 < std::uint64_t{capacity} * 3;
}

} // namespace nnh::detail
