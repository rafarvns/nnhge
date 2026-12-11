#pragma once
// Comparing the fake platform's recorded 2D items. A DrawItem2D has padding (on 64-bit hosts 4 bytes between `flip_y`
// and `texture`) that the engine never initialises, so two equal items can differ there: compare them by field, never
// with memcmp (the ASan run of 2026-12-11 failed gfx_replay_a_paused_tick_draws_the_held_frame only in the full suite's
// order, on those 4 bytes).

#include "nnh/platform/video.hpp"

namespace nnh_test {

/// Every field of `a` equals the same field of `b` (floats by value).
inline bool same_item(const nnh::platform::DrawItem2D& a, const nnh::platform::DrawItem2D& b) {
    return a.kind == b.kind && a.layer == b.layer && a.flip_x == b.flip_x && a.flip_y == b.flip_y &&
           a.texture == b.texture && a.region.x == b.region.x && a.region.y == b.region.y &&
           a.region.w == b.region.w && a.region.h == b.region.h && a.x == b.x && a.y == b.y && a.w == b.w &&
           a.h == b.h && a.pivot_x == b.pivot_x && a.pivot_y == b.pivot_y && a.rotation == b.rotation &&
           a.color.r == b.color.r && a.color.g == b.color.g && a.color.b == b.color.b && a.color.a == b.color.a;
}

/// The first `n` items of `a` and `b`, each by same_item().
inline bool same_items(const nnh::platform::DrawItem2D* a, const nnh::platform::DrawItem2D* b, int n) {
    for (int i = 0; i < n; ++i)
        if (!same_item(a[i], b[i])) return false;
    return true;
}

} // namespace nnh_test
