#include "frame_probe_scene.hpp"

#include <cstdio>
#include <nnh/debug.hpp>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/memory.hpp>
#include <nnh/time.hpp>

namespace {

const char* const kCaseNames[] = {"empty", "scene", "fill", "draws"};

double ms(nnh::Duration d) { return static_cast<double>(d.ns) / 1e6; }

void add(nnh::profile::FrameParts& s, const nnh::profile::FrameParts& p) {
    s.game += p.game;
    s.submit += p.submit;
    s.engine += p.engine;
    s.wait += p.wait;
    s.gpu_wait += p.gpu_wait;
    s.idle += p.idle;
    s.load += p.load;
    s.gpu += p.gpu;
    s.gpu_measured = p.gpu_measured;
}

nnh::Duration div(nnh::Duration d, int n) { return nnh::Duration{d.ns / n}; }

} // namespace

FrameProbeScene::FrameProbeScene(World& world, Demos& demos) : world_(world), demos_(demos) {
    tunes_[0] = nnh::live::tune("probe/case", &case_, kCaseNames);
    tunes_[1] = nnh::live::tune("probe/ship", &ship_);
    tunes_[2] = nnh::live::tune("probe/load", &load_ms_, {.min = 0, .max = 8, .step = 1});
    tunes_[3] = nnh::live::action("probe/parts", &parts_action, this);
    tunes_[4] = nnh::live::action("probe/vram", &vram_action, this);
    tunes_[5] = nnh::live::action("probe/clock", &clock_action, this);
    tunes_[6] = nnh::live::action("probe/keep", &keep_action, this);
    tunes_[7] = nnh::live::action("probe/judge", &judge_action, this);
}

void FrameProbeScene::on_enter() {
    t_ = 0;
    summed_ = 0;
    sum_ = avg_ = {};
    NNH_LOG_INFO(example, "probe: ready");
}

void FrameProbeScene::update() {
    ++t_;
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    if (nnh::input::pressed(nnh::Button::B) && demos_.showcase != nullptr) {
        return nnh::scenes::replace(*demos_.showcase);
    }
    if (tunes_[0].changed()) NNH_LOG_INFO(example, "probe: case %s", kCaseNames[static_cast<int>(case_)]);
    if (load_ms_ > 0) nnh::profile::busy(nnh::Duration::from_ms(load_ms_)); // the game's own known load (AC-4)
    add(sum_, nnh::profile::frame_parts());
    if (++summed_ == 60) {
        avg_ = {div(sum_.game, 60), div(sum_.submit, 60), div(sum_.engine, 60), div(sum_.gpu_wait, 60),
                div(sum_.idle, 60), div(sum_.wait, 60), div(sum_.load, 60), div(sum_.gpu, 60), sum_.gpu_measured};
        sum_ = {};
        summed_ = 0;
    }
}

void FrameProbeScene::draw() {
    nnh::Camera3D cam;
    cam.position = {0, 2.0f, 6.5f};
    nnh::gfx3d::point_at(cam, {0, 0.4f, 0});
    nnh::gfx3d::set_camera(nnh::Screen::Top, cam);
    const float spin = static_cast<float>(t_) * 0.02f;
    const nnh::Quat turn = nnh::quat_axis_angle({0, 1, 0}, spin);
    switch (case_) {
    case Case::Empty: break;
    case Case::Scene:
        nnh::gfx3d::draw(nnh::Screen::Top, world_.floor, nnh::Transform3D{.scale = {8, 1, 8}});
        if (ship_) {
            nnh::gfx3d::draw(nnh::Screen::Top, world_.ship, nnh::Transform3D{.position = {0, 0.8f, 0}, .rotation = turn});
        }
        nnh::gfx3d::draw(nnh::Screen::Top, world_.pylon, nnh::Transform3D{.position = {-2.2f, 0, -1}});
        for (int i = 0; i < 3; ++i) {
            nnh::gfx3d::draw(nnh::Screen::Top, world_.sphere,
                             nnh::Transform3D{.position = {1.6f + 0.9f * static_cast<float>(i), 0.5f, -0.8f},
                                              .scale = {0.8f, 0.8f, 0.8f}});
        }
        break;
    case Case::Fill: { // six blended planes covering the whole top screen: pixels, few draws
        static const nnh::Material3D glass{.base_color = {120, 180, 255, 60}, .alpha = nnh::AlphaMode::Blend,
                                           .lit = false, .cull_back = false};
        for (int i = 0; i < 6; ++i) {
            nnh::gfx3d::draw(nnh::Screen::Top, world_.cube,
                             nnh::Transform3D{.position = {0, 0.4f, 3.5f - 0.3f * static_cast<float>(i)},
                                              .scale = {12, 8, 0.02f}},
                             {.material = &glass});
        }
        break;
    }
    case Case::Draws: // 120 small cubes: draws, few pixels
        for (int i = 0; i < 120; ++i) {
            const float x = -3.0f + 0.5f * static_cast<float>(i % 12);
            const float z = -2.0f + 0.5f * static_cast<float>(i / 12);
            nnh::gfx3d::draw(nnh::Screen::Top, world_.cube,
                             nnh::Transform3D{.position = {x, 0.1f, z}, .rotation = turn,
                                              .scale = {0.12f, 0.12f, 0.12f}});
        }
        break;
    }
    draw_bottom();
}

void FrameProbeScene::draw_bottom() const {
    const int line = nnh::debug::line_height();
    const nnh::Screen b = nnh::Screen::Bottom;
    nnh::debug::printf(b, 8, 8, "FRAME PROBE: case %s%s, load %d ms", kCaseNames[static_cast<int>(case_)],
                       ship_ ? "" : " (no ship)", load_ms_);
    nnh::debug::printf(b, 8, 8 + 2 * line, "game   %5.2f ms   submit %5.2f ms", ms(avg_.game), ms(avg_.submit));
    nnh::debug::printf(b, 8, 8 + 3 * line, "engine %5.2f ms   wait   %5.2f ms", ms(avg_.engine), ms(avg_.wait));
    if (avg_.gpu_measured)
        nnh::debug::printf(b, 8, 8 + 4 * line, "gpu    %5.2f ms (wait %5.2f, idle %5.2f)", ms(avg_.gpu),
                           ms(avg_.gpu_wait), ms(avg_.idle));
    else
        nnh::debug::print(b, 8, 8 + 4 * line, "gpu    not measured here");
    nnh::debug::printf(b, 8, 8 + 5 * line, "load   %5.2f ms", ms(avg_.load));
    char text[nnh::profile::kMeterLineChars];
    nnh::profile::format(text, sizeof text, nnh::profile::headroom_result());
    nnh::debug::print(b, 8, 8 + 7 * line, text);
    nnh::debug::print(b, 8, 8 + 9 * line, "B: back   SELECT+R: overlay pages");
}

void FrameProbeScene::log_parts() const {
    NNH_LOG_INFO(example, "parts: %s game %.2f submit %.2f engine %.2f wait %.2f gpu %.2f idle %.2f load %.2f ms%s",
                 kCaseNames[static_cast<int>(case_)], ms(avg_.game), ms(avg_.submit), ms(avg_.engine), ms(avg_.wait),
                 ms(avg_.gpu_wait), ms(avg_.idle), ms(avg_.load), avg_.gpu_measured ? "" : " (gpu not measured)");
}

void FrameProbeScene::log_vram() const {
    const std::size_t targets = nnh::mem::tag_stats(nnh::mem::engine_targets_tag()).bytes;
    const std::size_t total = nnh::mem::region_stats(nnh::MemRegion::Vram).bytes;
    const std::size_t reserved = nnh::mem::region_reserved(nnh::MemRegion::Vram);
    const bool pass = targets > 0 && targets == reserved && total >= targets;
    NNH_LOG_INFO(example, "vram: targets %zu total %zu other %zu: %s", targets, total, total - targets,
                 pass ? "PASS" : "FAIL");
}

void FrameProbeScene::log_clock() const {
    // What the engine's four stamps cost a frame: the same clock read, 4000 times.
    const nnh::Duration start = nnh::time::now();
    volatile std::int64_t sink = 0;
    for (int i = 0; i < 4000; ++i) sink = sink + nnh::time::now().ns;
    const std::int64_t per_read = (nnh::time::now().ns - start.ns) / 4000;
    NNH_LOG_INFO(example, "probe: clock read %lld ns, 4 per frame = %.2f us", static_cast<long long>(per_read),
                 static_cast<double>(per_read) * 4 / 1000.0);
}

void FrameProbeScene::parts_action(void* self) { static_cast<FrameProbeScene*>(self)->log_parts(); }
void FrameProbeScene::vram_action(void* self) { static_cast<FrameProbeScene*>(self)->log_vram(); }
void FrameProbeScene::clock_action(void* self) { static_cast<FrameProbeScene*>(self)->log_clock(); }

void FrameProbeScene::keep_action(void* self) {
    auto& s = *static_cast<FrameProbeScene*>(self);
    if (s.kept_count_ == kProbeKept) s.kept_count_ = 0; // an eighth starts a new set
    s.kept_[s.kept_count_++] = nnh::profile::headroom_result();
    char line[nnh::profile::kMeterLineChars];
    nnh::profile::format(line, sizeof line, s.kept_[s.kept_count_ - 1]);
    NNH_LOG_INFO(example, "probe: kept %d, %s", s.kept_count_, line);
}

void FrameProbeScene::judge_action(void* self) {
    auto& s = *static_cast<FrameProbeScene*>(self);
    char line[160];
    judge_probes(s.kept_, s.kept_count_, line, static_cast<int>(sizeof line));
    NNH_LOG_INFO(example, "%s", line);
}
