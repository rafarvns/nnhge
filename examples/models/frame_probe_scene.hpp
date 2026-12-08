#pragma once
// The models frame probe page (spec 038 part A; LEFT in the showcase, MODELS_DEMO=probe): a steady frame for the
// headroom probe and the frame's parts, with live values a script sets —
//   probe/case   empty | scene | fill | draws: nothing; the ship, pylon, spheres and floor; six blended full-screen
//                planes (fill-heavy); 120 small cubes (draw-heavy)
//   probe/ship   the ship shown (a part of the scene to hide: FR-5)
//   probe/load   a known busy load in ms each frame (profile::busy, AC-4)
// and actions: probe/parts logs the last 60 frames' parts ("parts: <case> game .. submit .. engine .. wait .. gpu ..
// idle .. load .. ms"), probe/vram the VRAM in use ("vram: targets <b> total <b> other <b>: PASS|FAIL"), probe/clock the
// stamps' cost ("probe: clock read <n> ns, 4 per frame = <us> us"). Logs "probe: ready" on entering and "probe: case
// <name>" on a change. B: the showcase; START: quit. Scripts: tests/probe.nnhs, parts.nnhs, vram.nnhs.

#include <cstdint>
#include <nnh/live.hpp>
#include <nnh/profile.hpp>
#include <nnh/scene.hpp>

#include "world.hpp"

class FrameProbeScene : public nnh::Scene {
public:
    /// Registers the live values at once (a script resolves their names from the start).
    FrameProbeScene(World& world, Demos& demos);
    void on_enter() override;
    void update() override;
    void draw() override;

    enum class Case : std::uint8_t { Empty, Scene, Fill, Draws };

private:
    void draw_bottom() const;
    void log_parts() const;
    void log_vram() const;
    void log_clock() const;
    static void parts_action(void* self);
    static void vram_action(void* self);
    static void clock_action(void* self);

    World& world_;
    Demos& demos_;
    Case case_ = Case::Scene;
    bool ship_ = true;
    int load_ms_ = 0;
    int t_ = 0;
    nnh::live::Handle tunes_[6];
    // The parts averaged over blocks of 60 frames (the last whole block).
    nnh::profile::FrameParts sum_{};
    nnh::profile::FrameParts avg_{};
    int summed_ = 0;
};
