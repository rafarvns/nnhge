// A line's time and its reveal (spec 036 FR-3, FR-4, AC-1, AC-2; plan "Timing and reveal"): pure functions in whole
// frames from FrameTime ticks, rounded once; the reveal is monotonic, whole `lead` frames before the end, the same every
// run.

#include "dialogue/line_timing.hpp"
#include "nnh/time.hpp"
#include "test.hpp"

using namespace nnh::detail;
using nnh::Duration;
using nnh::FrameTime;
using nnh::Frames;

namespace {

LineTiming defaults() {
    LineTiming t;
    t.base = FrameTime(Duration::from_ms(1200)).ticks;
    t.per_char = FrameTime(Duration::from_ms(55)).ticks;
    t.min_text = FrameTime(Duration::from_ms(2500)).ticks;
    t.tail = FrameTime(Duration::from_ms(300)).ticks;
    return t;
}

} // namespace

NNH_TEST(explicit_wins_over_voice_and_text) {
    const LineTiming t = defaults();
    CHECK(line_frames(t, FrameTime(Frames{30}), 24000, 16000, 10) == 30);
    CHECK(line_frames(t, FrameTime(Duration::from_ms(510)), 0, 0, 100) == 31); // 30.6 frames → 31
    CHECK(line_frames(t, FrameTime::from_ticks(100), 0, 0, 0) == 1);           // at least one frame
}

NNH_TEST(voice_frames_plus_tail_90_20_is_110) {
    LineTiming t = defaults();
    t.tail = FrameTime(Frames{20}).ticks;
    CHECK(line_frames(t, FrameTime{}, 24000, 16000, 50) == 110); // 1.5 s at 16 kHz = 90 frames
    CHECK(clip_frames_60(24001, 16000) == 91);                   // a part of a frame is a whole one
    CHECK(clip_frames_60(0, 16000) == 0 && clip_frames_60(100, 0) == 0);
    t = defaults();
    CHECK(line_frames(t, FrameTime{}, 24000, 16000, 50) == 108); // the default tail: 18 frames
}

NNH_TEST(text_base_plus_per_char_rounded_once) {
    LineTiming t = defaults();
    t.min_text = 0;
    // 1.2 s + 30 × 55 ms = 2.85 s = 171 frames (3.3 frames rounded per character would give 162)
    CHECK(line_frames(t, FrameTime{}, 0, 0, 30) == 171);
    CHECK(line_frames(t, FrameTime{}, 0, 0, 1) == 75); // 72 + 3.3, half up
    CHECK(line_frames(t, FrameTime{}, 0, 0, 0) == 72);
}

NNH_TEST(text_minimum_150) {
    const LineTiming t = defaults();
    CHECK(line_frames(t, FrameTime{}, 0, 0, 5) == 150);   // 88.5 frames from the text: the minimum
    CHECK(line_frames(t, FrameTime{}, 0, 0, 40) == 204);  // 72 + 132
}

NNH_TEST(reveal_monotonic_whole_lead_before_end) {
    const int length = 40, total = 200, lead = 42;
    int last = 0;
    bool monotonic = true;
    for (int e = 0; e < total; ++e) {
        const int v = reveal_before_end(length, e, total, lead);
        monotonic = monotonic && v >= last && v <= length;
        last = v;
    }
    CHECK(monotonic);
    CHECK(reveal_before_end(length, 0, total, lead) == 1);
    CHECK(reveal_before_end(length, total - lead - 1, total, lead) == length);
    const int span = total - lead; // ceil: the last character comes in when length × (e + 1) / span passes length − 1
    CHECK(reveal_before_end(length, span * (length - 1) / length - 1, total, lead) == length - 1);
    CHECK(reveal_before_end(0, 5, total, lead) == 0);
}

NNH_TEST(reveal_same_sequence_twice) {
    unsigned a = 0x811C9DC5u, b = 0x811C9DC5u;
    for (int e = 0; e < 300; ++e) a = (a ^ static_cast<unsigned>(reveal_before_end(57, e, 260, 42))) * 0x01000193u;
    for (int e = 0; e < 300; ++e) b = (b ^ static_cast<unsigned>(reveal_before_end(57, e, 260, 42))) * 0x01000193u;
    CHECK(a == b);
}

NNH_TEST(reveal_fixed_rate) {
    std::uint32_t rate = 0;
    CHECK(line_reveal_rate(0.5f, rate) && rate == 0x8000u);
    CHECK(reveal_fixed(10, 0, rate) == 0 && reveal_fixed(10, 1, rate) == 1 && reveal_fixed(10, 5, rate) == 3);
    CHECK(reveal_fixed(10, 100, rate) == 10);
    CHECK(line_reveal_rate(3.0f, rate) && reveal_fixed(10, 0, rate) == 3);
    CHECK(!line_reveal_rate(0.0f, rate) && !line_reveal_rate(-1.0f, rate));
}

NNH_TEST(reveal_short_line_whole_on_first_frame) {
    CHECK(reveal_before_end(12, 0, 10, 42) == 12); // shorter than the lead: whole at once
    CHECK(reveal_before_end(12, 0, 42, 42) == 12);
}
