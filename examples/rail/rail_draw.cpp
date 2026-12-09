// The rail example's drawing: the chase camera from the curve's frame on the top screen, the course seen from above
// on the bottom screen, the HUD (see rail_scene.hpp). -ffp-contract=off.

#include <cstdio>

#include <nnh/gfx.hpp>
#include <nnh/gfx3d.hpp>
#include <nnh/time.hpp>

#include "rail_scene.hpp"

namespace {

constexpr int kDots = 60; // points drawn along the rail

nnh::Color marker_color(int flash, bool picked, bool on_rail) {
    if (flash > 0) return nnh::rgb(255, 90, 60);
    if (picked) return nnh::rgb(255, 230, 80);
    return on_rail ? nnh::rgb(140, 255, 160) : nnh::rgb(170, 190, 255);
}

} // namespace

nnh::Camera3D RailScene::chase_camera() const {
    const nnh::CurveFrame f = ship_.frame(track_.curve);
    nnh::Camera3D cam;
    cam.position = f.position - f.forward * 9.0f + f.up * 3.5f;
    nnh::gfx3d::point_at(cam, f.position + f.forward * 14.0f, f.up);
    cam.far_plane = 400.0f;
    return cam;
}

nnh::Camera3D RailScene::map_camera() const {
    // Straight down on the course's middle, north (−z) at the top of the bottom screen.
    nnh::Camera3D cam;
    cam.position = {5, 200, -140};
    cam.projection = nnh::Projection::Orthographic;
    cam.ortho_height = 320.0f;
    cam.near_plane = 1.0f;
    cam.far_plane = 400.0f;
    nnh::gfx3d::point_at(cam, {5, 0, -140}, {0, 0, -1});
    return cam;
}

void RailScene::draw_top() {
    const nnh::Screen top = nnh::Screen::Top;
    nnh::gfx3d::set_camera(top, chase_camera());
    const nnh::CurveFrame f = ship_.frame(track_.curve);
    nnh::gfx3d::draw(top, ship_mesh_,
                     nnh::Transform3D{.position = f.position, .rotation = nnh::look_rotation(f.forward, f.up),
                                      .scale = {0.8f, 0.8f, 0.8f}});
    const float length = track_.curve.length();
    for (int i = 0; i < kDots; ++i) {
        const float d = length * static_cast<float>(i) / static_cast<float>(kDots - 1);
        if (d < ship_.distance() + 3.0f || d > ship_.distance() + 120.0f) continue; // only ahead of the ship
        nnh::gfx3d::draw(top, dot_, nnh::Transform3D{.position = track_.curve.position_at(d)});
    }
    for (int i = 0; i < track_.markers; ++i) {
        const nnh::Sphere& s = track_.spheres[i];
        const nnh::Color c = marker_color(flash_[i], i == picked_, track_.layers[i] == kOnRail);
        const float r = s.radius * 0.6f;
        nnh::gfx3d::draw(top, marker_meshes_[i],
                         nnh::Transform3D{.position = s.center - nnh::Vec3{0, s.radius * 0.5f, 0}, .rotation = spin_[i],
                                          .scale = nnh::Vec3{r * pop_[i].x, r * pop_[i].y, r * pop_[i].z}},
                         {.tint = c});
        nnh::gfx3d::draw(top, ball_, nnh::Transform3D{.position = s.center, .scale = {s.radius, s.radius, s.radius}},
                         {.tint = c});
    }
    for (const Shot& s : shots_) {
        if (s.life > 0)
            nnh::gfx3d::draw(top, ball_, nnh::Transform3D{.position = s.position, .scale = {0.35f, 0.35f, 0.35f}},
                             {.tint = nnh::rgb(255, 255, 120)});
    }
    char line[96];
    std::snprintf(line, sizeof line, "d %.1f / %.1f  v %.1f  stretch %d  hits %d", static_cast<double>(ship_.distance()),
                  static_cast<double>(length), static_cast<double>(ship_.speed()), ship_.stretch(), hits_);
    nnh::gfx::draw_text(top, {6, 6}, line, {.shadow = true, .layer = 14, .ignore_camera = true});
    nnh::gfx::draw_text(top, {6, 224}, "A fire  B restart  Y check  X bench",
                        {.color = nnh::rgb(170, 180, 200), .layer = 14, .ignore_camera = true});
}

void RailScene::draw_bottom() {
    const nnh::Screen bottom = nnh::Screen::Bottom;
    // Only the top screen draws 3D: the map is 2D, each point placed by the map camera's to_screen (its 400-pixel
    // picture, the middle 320 pixels on this screen: kMapCrop).
    const nnh::Camera3D map = map_camera();
    const auto at = [&map](nnh::Vec3 p) {
        const nnh::Vec2 px = nnh::gfx3d::to_screen(map, p).pixel;
        return nnh::Vec2{px.x - kMapCrop, px.y};
    };
    const float length = track_.curve.length();
    nnh::Vec2 previous = at(track_.curve.position_at(0.0f));
    for (int i = 1; i < kDots; ++i) {
        const float d = length * static_cast<float>(i) / static_cast<float>(kDots - 1);
        const nnh::Vec2 next = at(track_.curve.position_at(d));
        nnh::gfx::draw_line(bottom, previous, next, nnh::rgb(120, 220, 255));
        previous = next;
    }
    const float pixels_per_unit = 240.0f / map.ortho_height;
    for (int i = 0; i < track_.markers; ++i) {
        const nnh::Sphere& s = track_.spheres[i];
        const nnh::Vec2 c = at(s.center);
        const float r = s.radius * pop_[i].x * pixels_per_unit + 1.0f;
        const nnh::Color color = marker_color(flash_[i], i == picked_, track_.layers[i] == kOnRail);
        nnh::gfx::fill_rect(bottom, {c.x - r, c.y - r, 2 * r, 2 * r}, color);
    }
    const nnh::Vec2 ship = at(ship_.position(track_.curve));
    nnh::gfx::fill_rect(bottom, {ship.x - 3, ship.y - 3, 6, 6}, nnh::colors::white);
    nnh::gfx::draw_text(bottom, {6, 6}, "Touch a marker: picked by the map's ray",
                        {.shadow = true, .layer = 14, .ignore_camera = true});
    if (picked_ >= 0) {
        char line[64];
        std::snprintf(line, sizeof line, "marker %d (%s)", picked_, track_.layers[picked_] == kOnRail ? "on the rail"
                                                                                                        : "beside it");
        nnh::gfx::draw_text(bottom, {6, 222}, line, {.color = nnh::rgb(255, 230, 80), .layer = 14, .ignore_camera = true});
    }
}

void RailScene::draw() {
    draw_top();
    draw_bottom();
}
