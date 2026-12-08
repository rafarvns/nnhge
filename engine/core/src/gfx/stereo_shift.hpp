#pragma once
// 2D at a stereo depth (spec 041 D66), the pure parts: a recorded parallax (1/16 px at slider 1, or "the layer's"), an
// item's parallax in a frame (× slider, clamped by the comfort limits), the whole-pixel moves of the eyes
// (stereo::eye_shift) and moving a built pass's items. Internal (stereo_shift.cpp; unit tested in
// tests/gfx/test_stereo_shift.cpp). Linked only by the 3D pass (part A: stereo needs 3D draws).

#include <cstdint>

#include "nnh/platform/video.hpp"

namespace nnh::detail {

/// A DrawCommand's or TileSplit's parallax when it has none of its own: its layer's applies.
inline constexpr std::int16_t kLayerParallax = INT16_MIN;
/// Recorded parallaxes are in 1/16 px.
inline constexpr float kParallaxUnit = 16.0f;

/// Pixels at slider 1 → 1/16 px, rounded, clamped to ±stereo::kMaxParallax; non-finite → 0.
std::int16_t encode_parallax(float pixels);

/// A stereo frame's 2D numbers (the 3D pass fills it).
struct Shift2D {
    float scale = 0;      ///< a parallax at slider 1 → this frame: the separation's ratio to slider 1's (the slider
                          ///< unless max_behind caps it)
    float front = 0;      ///< the most a parallax may stand in front, pixels at the slider (max_pop_out); 0 = none
    float back = 0;       ///< the most behind (max_behind); 0 = none
    float layers[16] = {}; ///< each top layer's parallax this frame, pixels at the slider (the depth form resolved)
};

/// An item's parallax this frame: its own (× scale) or its layer's, clamped to [−front, back] where set.
float item_parallax(const Shift2D& frame, std::int16_t own, int layer);

/// Moves a 2D item `dx` pixels to the right (a line's end too).
void move_item(platform::DrawItem2D& item, int dx);

/// Eye 0 of a stereo frame: moves items [0, count) by their left eye's shift and leaves in `parallax[i]` the move from
/// the left eye's place to the right eye's (`parallax` holds each item's own parallax on entry, 1/16 px or
/// kLayerParallax). @return true when any item moves.
bool shift_items_left(const Shift2D& frame, platform::DrawItem2D* items, std::int16_t* parallax, int count);
/// Eye 1: moves items [0, count) by `delta[i]` (what shift_items_left left there).
void shift_items_right(platform::DrawItem2D* items, const std::int16_t* delta, int count);

} // namespace nnh::detail
