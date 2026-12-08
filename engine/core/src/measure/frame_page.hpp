#pragma once
// The overlay's Frame page (spec 038 FR-11; frame_page.cpp), for debug/overlay_pages.cpp. Debug/Development only.

#include "nnh/profile.hpp"

namespace nnh::detail {

/// The page was opened: its lost slots and stalls count from now.
void frame_page_opened();

/// Draws the page into the debug pass; `count_frame` adds the last frame interval to the page's meter (once per
/// display frame).
void frame_page_draw(bool count_frame);

/// What the page counted since it was opened (tests).
const profile::MeterCounts& frame_page_counts();

} // namespace nnh::detail
