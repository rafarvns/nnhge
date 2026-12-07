// A line's time and its reveal (line_timing.hpp). Pure; 64-bit integer arithmetic.

#include "dialogue/line_timing.hpp"

namespace nnh::detail {

namespace {

/// Whole frames of a non-negative tick count, half up.
std::int64_t round_frames(std::int64_t ticks) {
    return ticks <= 0 ? 0 : (ticks + FrameTime::kTicksPerFrame / 2) / FrameTime::kTicksPerFrame;
}

int at_least_one(std::int64_t frames) { return frames < 1 ? 1 : (frames > 0x7FFFFFFF ? 0x7FFFFFFF : static_cast<int>(frames)); }

} // namespace

int frames_of_ticks(std::int64_t ticks) { return at_least_one(round_frames(ticks)); }

int whole_frames(std::int64_t ticks) {
    const std::int64_t f = round_frames(ticks);
    return f > 0x7FFFFFFF ? 0x7FFFFFFF : static_cast<int>(f);
}

int clip_frames_60(std::uint32_t frames, std::uint32_t rate) {
    if (rate == 0) return 0;
    return static_cast<int>((static_cast<std::uint64_t>(frames) * 60u + rate - 1) / rate);
}

int line_frames(const LineTiming& t, FrameTime duration, std::uint32_t clip_frames, std::uint32_t clip_rate, int chars) {
    if (duration.valid() && duration.ticks > 0) return frames_of_ticks(duration.ticks);
    if (clip_rate > 0) {
        return at_least_one(clip_frames_60(clip_frames, clip_rate) + round_frames(t.tail));
    }
    std::int64_t ticks = static_cast<std::int64_t>(t.base) + static_cast<std::int64_t>(t.per_char) * (chars > 0 ? chars : 0);
    if (ticks < t.min_text) ticks = t.min_text;
    return frames_of_ticks(ticks);
}

int reveal_before_end(int length, int elapsed, int total, int lead) {
    if (length <= 0) return 0;
    const int span = total - lead > 1 ? total - lead : 1;
    const std::int64_t e = elapsed < 0 ? 1 : static_cast<std::int64_t>(elapsed) + 1;
    const std::int64_t v = (static_cast<std::int64_t>(length) * e + span - 1) / span;
    return v >= length ? length : static_cast<int>(v);
}

int reveal_fixed(int length, int elapsed, std::uint32_t rate) {
    if (length <= 0) return 0;
    const std::uint64_t e = elapsed < 0 ? 1u : static_cast<std::uint64_t>(elapsed) + 1u;
    const std::uint64_t v = (e * rate) >> 16;
    return v >= static_cast<std::uint64_t>(length) ? length : static_cast<int>(v);
}

bool line_reveal_rate(float chars_per_frame, std::uint32_t& out) {
    if (!(chars_per_frame > 0.0f) || !(chars_per_frame <= 65535.0f)) return false; // also NaN
    const auto bits = static_cast<std::uint32_t>(chars_per_frame * 65536.0f + 0.5f);
    out = bits > 0 ? bits : 1u;
    return true;
}

} // namespace nnh::detail
