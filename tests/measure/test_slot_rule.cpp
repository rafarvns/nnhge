// The frame meter's rule (src/measure/slot_rule.hpp, spec 038 D70): whole slots, late, stalls, the verdict.

#include "measure/slot_rule.hpp"
#include "test.hpp"

using nnh::Duration;
using nnh::detail::classify_frame;
using nnh::detail::judge;
using nnh::profile::MeterCounts;
using nnh::profile::Verdict;

namespace {
Duration us(std::int64_t v) { return Duration::from_us(v); }
} // namespace

NNH_TEST(slot_rule_16_7_is_one_slot) {
    const auto f = classify_frame(us(16'700));
    CHECK(f.slots == 1);
    CHECK(!f.late);
    CHECK(!f.stall);
    CHECK(classify_frame(us(16'667)).slots == 1); // the PC's 60 Hz
    CHECK(classify_frame(us(1)).slots == 1);      // a short frame still took a slot
}

NNH_TEST(slot_rule_34_ms_loses_one) {
    const auto f = classify_frame(us(34'000));
    CHECK(f.slots == 2);
    CHECK(!f.late);
    CHECK(!f.stall);
}

NNH_TEST(slot_rule_17_5_is_late_not_lost) {
    const auto f = classify_frame(us(17'500));
    CHECK(f.slots == 1);
    CHECK(f.late);
    CHECK(!classify_frame(us(17'000)).late); // within 2 % of 16.714 ms
    CHECK(classify_frame(us(17'100)).late);
}

NNH_TEST(slot_rule_100_ms_is_stall_losing_five) {
    const auto f = classify_frame(us(100'000));
    CHECK(f.slots == 6);
    CHECK(f.stall);
    CHECK(!f.late);
    CHECK(!classify_frame(us(41'000)).stall); // 2.45 slots: 2
    CHECK(classify_frame(us(42'000)).stall);  // 2.51 slots: 3
}

NNH_TEST(slot_rule_rounding_edges_25_ms) {
    CHECK(classify_frame(us(25'000)).slots == 1); // today's rule: 25 ms is not a missed slot
    CHECK(classify_frame(us(25'071)).slots == 2); // 1.5 slots, half up
    CHECK(classify_frame(us(25'070)).slots == 1);
    CHECK(classify_frame(us(25'200)).slots == 2);
}

NNH_TEST(slot_rule_verdict_judged_strict_measured_only) {
    MeterCounts c;
    CHECK(judge(c, true) == Verdict::None);
    CHECK(judge(c, false) == Verdict::None);
    c.frames = 600;
    c.slots = 600;
    CHECK(judge(c, true) == Verdict::Pass);
    CHECK(judge(c, false) == Verdict::MeasuredOnly);
    c.slots = 601;
    c.slots_lost = 1;
    CHECK(judge(c, true) == Verdict::Fail);
    CHECK(judge(c, false) == Verdict::MeasuredOnly);
}
