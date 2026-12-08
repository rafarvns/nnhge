// The comfort page's drawing (comfort_scene.hpp): the sky, the ship on the focal plane, a drone with a 2D reticle at
// its depth, debris flying past the camera, the HUD panel in front of the screen, the bottom screen's readout. The
// check pose: a crate through the comfort depth. -ffp-contract=off (CMakeLists.txt).

#include <cstdio>
#include <nnh/gfx.hpp>
#include <nnh/stereo.hpp>
#include <nnh/system.hpp>
#include <nnh/transform.hpp>

#include "comfort_scene.hpp"

namespace {

using nnh::Screen;

constexpr int kHudLayer = 12;
constexpr int kDebris = 6;
constexpr int kCycle = 240; ///< frames for a piece of debris to fly from 30 ahead to behind the camera

const nnh::Material3D kSky{.base_color = {24, 40, 110, 255}, .lit = false, .cull_back = false};
const nnh::Material3D kDrone{.base_color = {90, 220, 120, 255}, .shininess = 4};

/// The drone the reticle follows: between 4 and 9 units ahead, off to the side.
nnh::Vec3 drone_at(int t) {
    const nnh::SinCos a = nnh::sin_cos(static_cast<float>(t % 720) * (6.2831853f / 720.0f));
    return {1.6f * a.sin, 0.5f, -1.5f + 2.5f * a.cos};
}

} // namespace

void ComfortScene::draw_debris(int t) const {
    for (int i = 0; i < kDebris; ++i) {
        const int phase = (t + i * (kCycle / kDebris)) % kCycle;
        const float z = -25.0f + static_cast<float>(phase) * (32.0f / static_cast<float>(kCycle)); // to 7 (behind)
        const nnh::Vec3 p{static_cast<float>(i % 3 - 1) * 0.6f, static_cast<float>(i / 3) * 0.5f - 0.35f, z};
        const nnh::Quat spin = nnh::quat_axis_angle({0.6f, 0.8f, 0}, static_cast<float>(phase) * 0.05f);
        nnh::gfx3d::draw(Screen::Top, world_.cube, nnh::Transform3D{.position = p, .rotation = spin,
                                                                    .scale = {0.35f, 0.35f, 0.35f}});
    }
}

void ComfortScene::draw_hud() const {
    // Layer 12 stands 3 px in front of the screen (on_enter): the panel and its text move together, sharp.
    nnh::gfx::fill_rect(Screen::Top, {4, 4, 150, 30}, nnh::rgba(0, 0, 0, 150), {.layer = kHudLayer});
    nnh::gfx::draw_rect(Screen::Top, {4, 4, 150, 30}, nnh::rgb(120, 200, 255), {.layer = kHudLayer});
    nnh::gfx::draw_text(Screen::Top, {10, 9}, "HULL 87%\nSCORE 001200", {.layer = kHudLayer});
}

void ComfortScene::draw_reticle(const nnh::Camera3D& cam) const {
    const nnh::ScreenPoint p = nnh::gfx3d::to_screen(cam, drone_at(t_));
    if (!p.in_view) return;
    // A 2D marker at the drone's depth (spec 041 Q11): sharp pixels, the 2D budget, on the drone in both eyes.
    nnh::stereo::ParallaxScope at(Screen::Top, nnh::gfx3d::parallax(cam, p.depth, 1.0f));
    const nnh::Color green = nnh::rgb(120, 255, 140);
    const float r = 14.0f;
    nnh::gfx::draw_rect(Screen::Top, {p.pixel.x - r, p.pixel.y - r, 2 * r, 2 * r}, green, {.layer = kHudLayer});
    nnh::gfx::draw_line(Screen::Top, {p.pixel.x - r - 6, p.pixel.y}, {p.pixel.x - r + 4, p.pixel.y}, green,
                        {.layer = kHudLayer});
    nnh::gfx::draw_line(Screen::Top, {p.pixel.x + r - 4, p.pixel.y}, {p.pixel.x + r + 6, p.pixel.y}, green,
                        {.layer = kHudLayer});
}

void ComfortScene::draw_world(int t) const {
    const nnh::Camera3D cam = camera();
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::gfx3d::set_lighting(Screen::Top, nnh::Lighting{});
    nnh::gfx3d::draw(Screen::Top, world_.sphere, nnh::Transform3D{.scale = {10, 10, 10}},
                     {.material = &kSky, .group = nnh::DrawGroup3D::Background});
    const nnh::Quat yaw = nnh::quat_axis_angle({0, 1, 0}, static_cast<float>(t % 1440) * (6.2831853f / 1440.0f));
    nnh::gfx3d::draw(Screen::Top, world_.ship, nnh::Transform3D{.rotation = yaw}); // on the focal plane
    nnh::gfx3d::draw(Screen::Top, world_.sphere, nnh::Transform3D{.position = drone_at(t), .scale = {0.4f, 0.4f, 0.4f}},
                     {.material = &kDrone});
    draw_debris(t);
    draw_hud();
    draw_reticle(cam);
}

void ComfortScene::draw_check_pose() const {
    nnh::gfx3d::set_camera(Screen::Top, camera());
    nnh::gfx3d::set_lighting(Screen::Top, nnh::Lighting{});
    nnh::gfx3d::draw(Screen::Top, world_.sphere, nnh::Transform3D{.scale = {10, 10, 10}}, // call 0: the sky
                     {.material = &kSky, .group = nnh::DrawGroup3D::Background});
    nnh::gfx3d::draw(Screen::Top, world_.cube, nnh::Transform3D{.position = {0, 0, 2.4f}}); // call 1: 2.6 ahead
}

void ComfortScene::draw_bottom() const {
    const nnh::StereoReadout r = nnh::gfx3d::stereo_readout();
    const nnh::Camera3D cam = camera();
    const float slider = nnh::system::stereo_slider();
    char text[320];
    std::snprintf(text, sizeof text,
                  "models comfort (spec 041)\n%s\n\nslider %.2f  cut at %.2f\nnearest %+.1f #%d\nfarthest %+.1f #%d\n"
                  "under the HUD %+.1f  over %d/%d\n\nX check  Y bench\nB showcase  START quit",
                  status_, static_cast<double>(slider), static_cast<double>(nnh::gfx3d::comfort_depth(cam, slider)),
                  static_cast<double>(r.nearest), r.nearest_draw, static_cast<double>(r.farthest), r.farthest_draw,
                  static_cast<double>(r.under_zone ? r.zone_nearest : 0.0f), r.frames_over, r.frames);
    nnh::gfx::draw_text(Screen::Bottom, {8, 8}, text, {});
}
