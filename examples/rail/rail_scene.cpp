// The rail example's scene: loading, the flight, shots and picking (see rail_scene.hpp). -ffp-contract=off.

#include "rail_scene.hpp"

#include <cstdlib>
#include <cstring>

#include <nnh/input.hpp>
#include <nnh/log.hpp>

#include "self_check.hpp"

NNH_LOG_CHANNEL_EXTERN(example);

namespace {

constexpr float kShotSpeed = 90.0f; // units per second
constexpr int kShotLife = 50;       // frames
const nnh::Vec3 kOne{1, 1, 1};

const char* shot_env() { return std::getenv("RAIL_SHOT"); }

} // namespace

bool RailScene::load() {
    if (!track_.load("courses/canyon")) return false;
    nnh::Result<nnh::Mesh> ship = nnh::load_mesh("models/ship");
    nnh::Result<nnh::Mesh> ball = nnh::make_sphere(1.0f, 8, 12, {.base_color = nnh::rgba(255, 255, 255, 110),
                                                                 .alpha = nnh::AlphaMode::Blend, .lit = false});
    nnh::Result<nnh::Mesh> dot = nnh::make_cube(0.5f, {.base_color = nnh::rgb(120, 220, 255), .lit = false});
    if (!ship || !ball || !dot) {
        NNH_LOG_ERROR(example, "rail: a mesh failed to load");
        return false;
    }
    ship_mesh_ = std::move(ship.value());
    ball_ = std::move(ball.value());
    dot_ = std::move(dot.value());
    for (int i = 0; i < track_.markers; ++i) { // the models the course names, checked by the build
        nnh::Result<nnh::Mesh> m = nnh::load_mesh(nnh::data::path(track_.models[i]));
        if (!m) {
            NNH_LOG_ERROR(example, "rail: %s: %s", nnh::data::path(track_.models[i]), m.error().message);
            return false;
        }
        marker_meshes_[i] = std::move(m.value());
    }
    return true;
}

void RailScene::on_enter() {
    restart();
    if (const char* shot = shot_env(); shot != nullptr) apply_shot_mode(shot);
    if (const char* demo = std::getenv("RAIL_DEMO"); demo != nullptr && std::strcmp(demo, "bench") == 0)
        bench_.start(track_.curve);
}

void RailScene::restart() {
    ship_ = nnh::CurveCursor{0.0f, nnh::CurveEnd::Stop};
    ship_.set_profile(track_.profile());
    frame_ = 0;
    hits_ = 0;
    picked_ = -1;
    for (Shot& s : shots_) s.life = 0;
    for (int i = 0; i < Track::kMaxMarkers; ++i) {
        flash_[i] = 0;
        pop_[i] = kOne;
        spin_[i] = {};
    }
    tweens_.kill_all();
    NNH_LOG_INFO(example, "rail: flight start, length %.3f", static_cast<double>(track_.curve.length()));
}

// RAIL_SHOT: course (the default flight), markers (every marker picked in turn), shots (auto-fire), pick (marker 1).
void RailScene::apply_shot_mode(const char* shot) {
    if (std::strcmp(shot, "shots") == 0) auto_fire_ = true;
    if (std::strcmp(shot, "markers") == 0) ship_.set_distance(55.0f); // the bend's markers ahead
    if (std::strcmp(shot, "pick") == 0) {
        const nnh::ScreenPoint p = nnh::gfx3d::to_screen(map_camera(), track_.spheres[1].center);
        pick({p.pixel.x - kMapCrop, p.pixel.y});
    }
}

void RailScene::fire() {
    for (Shot& s : shots_) {
        if (s.life > 0) continue;
        const nnh::CurveFrame f = ship_.frame(track_.curve);
        s.position = f.position + f.forward * 1.5f;
        s.velocity = f.forward * (kShotSpeed / 60.0f);
        s.life = kShotLife;
        return;
    }
}

void RailScene::move_shots() {
    for (Shot& s : shots_) {
        if (s.life <= 0) continue;
        const nnh::Vec3 to = s.position + s.velocity;
        nnh::collision::Hit3 hit;
        if (nnh::collision::segment_cast(s.position, to, track_.view(), hit)) { // the whole move: never tunnels
            ++hits_;
            flash_[hit.index] = 20;
            NNH_LOG_INFO(example, "rail: frame %d shot hit marker %d at %.3f", frame_, hit.index,
                         static_cast<double>(hit.fraction));
            s.life = 0;
            continue;
        }
        s.position = to;
        --s.life;
    }
}

void RailScene::pick(nnh::Vec2 pixel) {
    const nnh::Ray3 ray = nnh::gfx3d::screen_ray(map_camera(), {pixel.x + kMapCrop, pixel.y}); // see kMapCrop
    nnh::collision::Hit3 hit;
    if (!nnh::collision::raycast(ray, 1000.0f, track_.view(), hit)) {
        NNH_LOG_INFO(example, "rail: touch %.0f,%.0f picked nothing", static_cast<double>(pixel.x),
                     static_cast<double>(pixel.y));
        return;
    }
    picked_ = hit.index;
    tweens_.kill_target(&pop_[picked_]);
    tweens_.kill_target(&spin_[picked_]); // a second pick turns on from where the first left it (no two writers)
    tweens_.from_to(&pop_[picked_], nnh::Vec3{1.8f, 1.8f, 1.8f}, kOne, nnh::Frames{24}, {.ease = nnh::Ease::BackOut});
    tweens_.by(&spin_[picked_], nnh::quat_axis_angle({0, 1, 0}, 3.0f), nnh::Frames{30}, {.ease = nnh::Ease::CubicOut});
    NNH_LOG_INFO(example, "rail: touch %.0f,%.0f picked marker %d (%s)", static_cast<double>(pixel.x),
                 static_cast<double>(pixel.y), picked_, track_.layers[picked_] == kOnRail ? "on the rail" : "beside");
}

void RailScene::update() {
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    if (nnh::input::pressed(nnh::Button::B)) restart();
    if (nnh::input::pressed(nnh::Button::Y)) {
        const RailCheck c = rail_self_check();
        const bool ok = c.sum == kRailGolden && c.operations == kRailOperations && c.new_calls == 0;
        NNH_LOG_INFO(example, "rail: self-check %d operations, %u new, sum %08X", c.operations,
                     static_cast<unsigned>(c.new_calls), c.sum);
        NNH_LOG_INFO(example, "rail: %s %08X", ok ? "PASS" : "FAIL", c.sum);
    }
    if (nnh::input::pressed(nnh::Button::X)) bench_.start(track_.curve);
    bench_.update();
    if (nnh::input::pressed(nnh::Button::A) || (auto_fire_ && frame_ % 12 == 0)) fire();
    if (nnh::input::touch_started()) {
        const nnh::TouchPoint t = nnh::input::touch_position();
        pick({static_cast<float>(t.x), static_cast<float>(t.y)});
    }
    ++frame_;
    ship_.advance(track_.curve);
    move_shots();
    for (int& f : flash_) f = f > 0 ? f - 1 : 0;
    if (frame_ % 60 == 0) {
        const nnh::Vec3 p = ship_.position(track_.curve);
        NNH_LOG_INFO(example, "rail: frame %d at %.3f,%.3f,%.3f d=%.3f v=%.3f stretch %d", frame_,
                     static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z),
                     static_cast<double>(ship_.distance()), static_cast<double>(ship_.speed()), ship_.stretch());
    }
    if (ship_.reached_end()) NNH_LOG_INFO(example, "rail: frame %d end of the rail, %d hits", frame_, hits_);
}
