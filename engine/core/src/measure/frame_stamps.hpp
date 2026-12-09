#pragma once
// The frame's stamps (spec 038 D70, D71): four clock reads per display frame in Debug and Development builds, taken by
// app.cpp and, for paused ticks, by app/dev_pause.cpp (Release takes none: every call sits in an if-constexpr branch).
// At each present point (right after the platform's wait) the frame interval and the frame's parts are computed, the
// operator new count is snapshotted, then the present hook runs (the headroom probe's load).

#include <cstdint>

#include "nnh/profile.hpp"

namespace nnh::detail {

void stamp_entry();       ///< ① frame() entry, or a paused tick before its replay (② = ① until stamp_submitted())
void stamp_submitted();   ///< ② right after platform::end_frame()
void stamp_before_wait(); ///< ③ right before platform::begin_frame()
void stamp_present();     ///< ④ right after it: the present point
void stamps_reset();      ///< nnh::init()

/// Adds `ns` of busy load to the frame that runs from the present point just taken (the probe's load).
void stamps_add_load(std::int64_t ns);

/// The previous frame's parts.
const profile::FrameParts& stamps_last_parts();

/// Runs right after each present point when set (the headroom probe, headroom_run.cpp); null otherwise.
extern void (*g_present_hook)();

} // namespace nnh::detail
