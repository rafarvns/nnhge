// The frame meter's rule (slot_rule.hpp, spec 038 D70).

#include "measure/slot_rule.hpp"

namespace nnh::detail {

SlotFrame classify_frame(Duration interval) {
    const std::int64_t slot = profile::kDisplaySlot.ns;
    SlotFrame f;
    // Half up: a frame over 1.5 slots (25.07 ms) missed its refresh.
    f.slots = static_cast<int>((interval.ns * 2 + slot) / (slot * 2));
    if (f.slots < 1) f.slots = 1;
    f.late = f.slots == 1 && interval.ns * 50 > slot * 51; // more than 2 % over one slot
    f.stall = f.slots >= 3;
    return f;
}

profile::Verdict judge(const profile::MeterCounts& counts, bool judged) {
    if (counts.frames == 0) return profile::Verdict::None;
    if (!judged) return profile::Verdict::MeasuredOnly;
    return counts.slots_lost == 0 ? profile::Verdict::Pass : profile::Verdict::Fail;
}

} // namespace nnh::detail
