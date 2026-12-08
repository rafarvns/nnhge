// rail: 3D motion and collision (spec 042). A ship flies a course loaded from a data asset (assets/courses/
// canyon.course: Vec3 control points, a speed profile, markers with model references the build checks) along a
// Curve3 with a CurveCursor; shots are tested by segment against the marker spheres; a touch on the bottom screen's
// map picks a marker by the camera's ray; a picked marker pops and spins with Vec3 and Quat tweens. A fires, B restarts,
// Y logs the self-check, X runs the bench, START quits.
//
// RAIL_DEMO=check runs the self-check at start with 3D drawing off ("rail: PASS <sum>", 50,000 operations, 0 new);
// RAIL_DEMO=bench starts the bench. RAIL_SHOT=course|markers|shots|pick sets up a screenshot:
//   RAIL_SHOT=pick NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/rail.png build/pc-debug/examples/rail/rail.exe
// Console test (spec 013): nnh run rail --script examples/rail/tests/check.nnhs

#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

#include <nnh/app.hpp>
#include <nnh/checksum.hpp>
#include <nnh/gfx.hpp>
#include <nnh/log.hpp>

#include "rail_scene.hpp"
#include "self_check.hpp"

NNH_LOG_CHANNEL(example);

namespace {

bool demo_is(const char* name) {
    const char* demo = std::getenv("RAIL_DEMO");
    return demo != nullptr && std::strcmp(demo, name) == 0;
}

/// RAIL_DEMO=check: no 3D at all (FR-16: the pieces need no drawing), one frame, the verdict.
int run_check() {
    if (!nnh::init({.title = "NNHGE Rail"})) return 1;
    const RailCheck c = rail_self_check();
    NNH_LOG_INFO(example, "rail: self-check %d operations, %u new, sum %s", c.operations,
                 static_cast<unsigned>(c.new_calls), nnh::hex8(c.sum).text);
    const bool ok = c.sum == kRailGolden && c.operations == kRailOperations && c.new_calls == 0;
    NNH_LOG_INFO(example, "rail: %s %s", ok ? "PASS" : "FAIL", nnh::hex8(c.sum).text);
    while (nnh::frame()) {
    } // until NNH_EXIT_AFTER_FRAMES or the window closes
    nnh::shutdown();
    return 0;
}

} // namespace

int main() {
    if (demo_is("check")) return run_check();
    // 3D on both screens: the chase view and the map (about 160 draws a frame).
    if (!nnh::init({.title = "NNHGE Rail", .gfx = {.max_draws_3d = 256}})) return 1;
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(24, 30, 52));
    nnh::gfx::set_clear_color(nnh::Screen::Bottom, nnh::rgb(14, 18, 28));
    {
        std::unique_ptr<RailScene> scene(new (std::nothrow) RailScene());
        if (scene != nullptr && scene->load()) nnh::run(*scene); // until START
    } // the scene and its meshes go before the engine
    nnh::shutdown();
    return 0;
}
