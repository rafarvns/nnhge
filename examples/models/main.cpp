// models: 3D foundation (spec 026). Scenes:
//   showcase   a spinning textured ship converted from glTF, a checker floor, a code-built cube and sphere, a vertex-
//              coloured pylon, a cut-out fence, a blended glass pane, a directional and a circling point light; a 2D sky
//              under the world, the HUD and a name tag over it; touch buttons on the bottom screen. Circle Pad: orbit;
//              L/R: zoom; X: perspective/orthographic; SELECT: check; Y: bench; START: quit. With the 3D slider up
//              (simulator: F6/F7, F8 shows the right eye or an anaglyph) the top screen is drawn per eye; the
//              showcase logs "slider: <v>" and "eyes: <n>" when they change (spec 026b).
//   check      the 50 000-operation math script ("3d: <n> sum <x>" every 10 000, "3d: PASS <x>"), then fixed probe
//              scenes whose pixels are read back and compared with FR-10's formula ("3d pixels: PASS"), then the
//              stereo script ("3d-stereo: PASS <x>") and, with the slider up, a stereo probe scene in both eyes.
//   bench      AC-8's workloads timed: "3d bench: <case> avg <ms> worst <ms> missed <n>/600 cpu <ms>" and a verdict;
//              two stereo cases follow once the slider is up (tests/bench.nnhs sets it).
//   smoke      (DOWN in the showcase) a flat cube, then (A) a lit textured one; the backend logs "3d tilt: ..." at init.
//   presentation (UP in the showcase; spec 040) billboards, additive, overlay, nearfade, sky, fog and grey pages
//              (L/R), their check (X: self-check and probes) and bench (Y); B back. MODELS_SHOT=<page> starts on a page.
//   comfort    (RIGHT in the showcase; spec 041) stereo comfort: a limit of 8 px, the HUD at −3 px, a 2D reticle at a
//              drone's depth, debris passing the camera, the readout; X check, Y bench, B back. MODELS_SHOT=comfort.
//   probe      (LEFT in the showcase; spec 038) a steady frame for the headroom probe and the frame's parts: live values
//              probe/case (empty, scene, fill, draws), probe/ship, probe/load; actions probe/parts, probe/vram,
//              probe/clock (frame_probe_scene.hpp). Scripts: tests/probe.nnhs, parts.nnhs, vram.nnhs.
// MODELS_DEMO picks the first scene: showcase (default), check, bench, smoke, presentation, comfort, probe. Screenshots:
//   NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/models.png build/pc-debug/examples/models/models.exe
// Console test (spec 013): nnh run models --script examples/models/tests/check.nnhs

#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <nnh/app.hpp>
#include <nnh/gfx.hpp>

#include "bench_scene.hpp"
#include "check_scene.hpp"
#include "comfort_scene.hpp"
#include "frame_probe_scene.hpp"
#include "presentation_scene.hpp"
#include "showcase_scene.hpp"
#include "smoke_scene.hpp"
#include "world.hpp"

NNH_LOG_CHANNEL(example);

namespace {

/// The world and the scenes, on the heap (the 3DS main-thread stack is small).
struct Game {
    World world;
    Demos demos;
    ShowcaseScene showcase{world, demos};
    CheckScene check{world, demos};
    BenchScene bench{world, demos};
    SmokeScene smoke{world};
    PresentationScene presentation{world, demos};
    ComfortScene comfort{world, demos};
    FrameProbeScene probe{world, demos};

    Game() { demos = {&showcase, &check, &bench, &smoke, &presentation, &comfort, &probe}; }
    nnh::Scene& first() {
        const char* shot = std::getenv("MODELS_SHOT");
        if (demo_is("comfort") || (shot != nullptr && std::strcmp(shot, "comfort") == 0)) return comfort;
        if (demo_is("presentation") || shot != nullptr) return presentation;
        if (demo_is("check")) return check;
        if (demo_is("bench")) return bench;
        if (demo_is("smoke")) return smoke;
        if (demo_is("probe")) return probe;
        return showcase;
    }
};

} // namespace

int main() {
    // 3D on: up to 600 draws a frame (the bench draws 512).
    if (!nnh::init({.title = "NNHGE Models", .gfx = {.max_draws = 2048, .max_draws_3d = 600}})) return 1;
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(20, 24, 40));
    nnh::gfx::set_clear_color(nnh::Screen::Bottom, nnh::rgb(16, 18, 28));
    {
        std::unique_ptr<Game> game(new (std::nothrow) Game());
        if (game != nullptr && game->world.load()) nnh::run(game->first()); // until START
    } // the scenes and the world go before the engine
    nnh::shutdown();
    return 0;
}
