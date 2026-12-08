#pragma once
/// @file nnh/stereo.hpp
/// 2D at a stereo depth on the top screen (spec 041, decision D66): a layer's or a scope's draws stand in front of or
/// behind the screen by a parallax in pixels, applied by the engine as whole-pixel shifts of the 2D pass in each eye's
/// picture. Sprites, text, shapes, tile layers, particles and a UI's draw() all follow it; the debug overlay stays at
/// screen depth. See docs/api/stereo.md.
///
/// Experimental in 1.x: this header may change in a minor release; every change is listed in the changelog
/// (docs/api/stability.md).
///
/// A parallax is the horizontal separation of the two eyes' pictures in pixels at slider 1: negative in front of the
/// screen, positive behind, 0 (the default) at screen depth. Each frame it is scaled like the 3D picture (by the 3D
/// slider, or less where StereoSettings::max_behind caps the eye separation), clamped by the
/// top camera's comfort limits (StereoSettings::max_pop_out, max_behind in <nnh/gfx3d.hpp>) and split into whole
/// pixels per eye (eye_shift). It acts in frames that draw two pictures: in this version, frames with 3D draws on the
/// top screen (a frame with only 2D is one picture and every parallax does nothing). The depth form,
/// gfx3d::set_layer_depth(), is in <nnh/gfx3d.hpp>. No allocation; a game that sets nothing pays one flag test a frame.
///
/// @code
/// nnh::stereo::set_layer_parallax(nnh::Screen::Top, 12, -3);   // the HUD 3 px in front of the screen
/// {
///     nnh::stereo::ParallaxScope at(nnh::Screen::Top, nnh::gfx3d::parallax(cam, target_depth, 1));
///     nnh::gfx::draw(nnh::Screen::Top, reticle, target_pixel, {.layer = 12}); // at the target's depth
/// }
/// @endcode

#include <cstdint>

#include "nnh/gfx.hpp"

namespace nnh::stereo {

/// The largest |parallax| accepted, pixels at slider 1; more asserts and is clamped.
inline constexpr float kMaxParallax = 255.0f;

/// Sets the stereo depth of a top-screen 2D layer (0..15) as a parallax in pixels at slider 1. Persistent until
/// changed; reset by nnh::init(). Replaces a gfx3d::set_layer_depth() of the layer. The bottom screen, a bad layer, a
/// non-finite value or one past kMaxParallax assert (Release: ignored, or clamped).
void set_layer_parallax(Screen screen, int layer, float pixels);
/// The layer's parallax set by set_layer_parallax() (0 for the bottom screen, a bad layer, or a layer given a depth).
float layer_parallax(Screen screen, int layer);
/// Every layer of the screen back to screen depth (the depth form too).
void reset_layers(Screen screen);

/// Draws recorded while a scope lives (sprites, text, shapes, tile layers, particles, a UI's draw()) on the top screen
/// carry `pixels` (at slider 1, rounded to 1/16 px) instead of their layer's parallax. Scopes nest: the destructor
/// restores the outer one. A scope on the bottom screen asserts and does nothing.
class ParallaxScope {
public:
    ParallaxScope(Screen screen, float pixels);
    ~ParallaxScope();
    ParallaxScope(const ParallaxScope&) = delete;
    ParallaxScope& operator=(const ParallaxScope&) = delete;

private:
    std::int16_t previous_;
    bool top_;
};

/// The whole-pixel moves of the two eyes for a parallax already scaled to the current slider: P = the parallax rounded
/// to the nearest whole pixel (halves away from zero); left = −floor(P / 2), right = P − floor(P / 2). The separation
/// is exactly P and the right eye takes the odd pixel (5 → −2 / +3; −5 → +3 / −2). Pure; a non-finite value gives 0.
struct EyeShift {
    int left = 0;
    int right = 0;
};
EyeShift eye_shift(float parallax);

} // namespace nnh::stereo
