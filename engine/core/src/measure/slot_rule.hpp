#pragma once
// The frame meter's rule (spec 038 D70), pure: a frame interval rounded to whole display slots, late and stall frames,
// and the verdict from the counts. Tested in tests/measure/test_slot_rule.cpp.

#include "nnh/profile.hpp"

namespace nnh::detail {

/// One frame as the meter counts it.
struct SlotFrame {
    int slots = 0;      ///< whole display slots, half up, at least 1
    bool late = false;  ///< one slot, but more than 2 % over it
    bool stall = false; ///< 3 slots or more
};

/// Classifies a frame interval (> 0) against profile::kDisplaySlot.
SlotFrame classify_frame(Duration interval);

/// The verdict of `counts`: None without frames; MeasuredOnly when not `judged`; else Pass without a lost slot.
profile::Verdict judge(const profile::MeterCounts& counts, bool judged);

} // namespace nnh::detail
