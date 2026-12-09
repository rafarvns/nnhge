#pragma once
// The rail example's scene (spec 042): a ship follows the course's curve with its speed profile (CurveCursor), the top
// screen chases it with a camera built from the curve's frame; shots fly along the ship's forward and are tested by
// segment against the marker spheres every frame (no tunnelling); the bottom screen looks down on the course and a
// touch picks a marker by the camera's ray; a picked marker pops (a Vec3 tween) and spins (a Quat tween).
// A fires, Y logs the self-check, X runs the bench, B restarts the flight, START quits. Every 60 frames of a flight
// the ship's place is logged ("rail: frame 60 at x,y,z d=... v=..."): the same lines in the simulator and on the 3DS.

#include <nnh/collision3d.hpp>
#include <nnh/curve.hpp>
#include <nnh/gfx3d.hpp>
#include <nnh/mesh.hpp>
#include <nnh/scene.hpp>
#include <nnh/tween.hpp>

#include "bench.hpp"
#include "track.hpp"

/// The map on the bottom screen is the middle 320 pixels of the map camera's 400-pixel picture (gfx3d's camera
/// functions measure the top screen).
inline constexpr float kMapCrop = 40.0f;

class RailScene : public nnh::Scene {
public:
    bool load();
    void on_enter() override;
    void update() override;
    void draw() override;

private:
    struct Shot {
        nnh::Vec3 position{};
        nnh::Vec3 velocity{};
        int life = 0; ///< frames left; 0 = free
    };
    static constexpr int kShots = 8;

    void restart();
    void fire();
    void move_shots();
    void pick(nnh::Vec2 pixel);
    void apply_shot_mode(const char* shot);
    nnh::Camera3D chase_camera() const;
    nnh::Camera3D map_camera() const;
    void draw_top();
    void draw_bottom();

    Track track_;
    nnh::CurveCursor ship_{};
    Shot shots_[kShots];
    int frame_ = 0;
    int picked_ = -1;
    int flash_[Track::kMaxMarkers] = {};
    nnh::Vec3 pop_[Track::kMaxMarkers];
    nnh::Quat spin_[Track::kMaxMarkers];
    int hits_ = 0;
    bool auto_fire_ = false;
    nnh::TweenSet tweens_{*this, {.tweens = 32}};
    RailBench bench_;
    nnh::Mesh ship_mesh_, ball_, dot_;
    nnh::Mesh marker_meshes_[Track::kMaxMarkers];
};
