#pragma once
// The text counters (spec 039 FR-6, D68): bumped by localization when a language switch or a string reload takes effect
// and by the font module when a hot-reloaded font is committed, read by text caches at their first call of a frame to
// redraw keyed entries and entries in game fonts. A query for state, not an event: neither side links the other. Internal.

#include <cstdint>

namespace nnh::detail {

struct TextEpoch {
    std::uint32_t strings = 0; ///< language switches and string reloads
    std::uint32_t fonts = 0;   ///< font reloads
};

extern TextEpoch g_text_epoch;

} // namespace nnh::detail
