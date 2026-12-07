#pragma once
// A line's time and its reveal (spec 036 FR-3, FR-4; plan "Timing and reveal"): pure integer functions. Times are summed
// in FrameTime ticks (4096 per frame) and rounded once to whole frames, half up; a voice clip's length comes from its
// sample frames and rate (not from the audio output), so a line lasts the same frames everywhere. Tests:
// tests/dialogue/test_line_timing.cpp.

#include <cstdint>

#include "nnh/time.hpp"

namespace nnh::detail {

/// A queue's timing settings in ticks.
struct LineTiming {
    std::int32_t base = 0;     ///< a text's time: base + per_char × characters
    std::int32_t per_char = 0;
    std::int32_t min_text = 0; ///< the least a text's time gives
    std::int32_t tail = 0;     ///< after a voice clip
};

/// Whole frames of `ticks`, rounded half up, at least 1.
int frames_of_ticks(std::int64_t ticks);
/// Whole frames of `ticks`, rounded half up (0 for 0).
int whole_frames(std::int64_t ticks);

/// 60 Hz frames a clip of `frames` sample frames at `rate` Hz lasts, rounded up (0 without a rate).
int clip_frames_60(std::uint32_t frames, std::uint32_t rate);

/// A line's frames (FR-3): `duration` when > 0; else a clip (rate > 0) plus the tail; else base + per_char × `chars`,
/// at least min_text.
int line_frames(const LineTiming& t, FrameTime duration, std::uint32_t clip_frames, std::uint32_t clip_rate, int chars);

/// BeforeEnd (FR-4): the characters of `length` visible at `elapsed` (0-based) so that the whole text shows from
/// elapsed = total − lead − 1: span = max(1, total − lead), visible = min(length, ceil(length × (elapsed + 1) / span)).
int reveal_before_end(int length, int elapsed, int total, int lead);

/// Fixed (FR-4): min(length, floor(rate × (elapsed + 1))) for a 16.16 rate.
int reveal_fixed(int length, int elapsed, std::uint32_t rate);

/// A characters-per-frame rate in 16.16 (exact for dyadic rates); false when not finite or not > 0.
bool line_reveal_rate(float chars_per_frame, std::uint32_t& out);

} // namespace nnh::detail
