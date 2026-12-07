// determinism: the deterministic game-logic kit (spec 037). A field of hashed stars (nnh::hash), a ship smoothed
// towards the touched point (nnh::smooth), slow motion and hit-stop from a step clock that also drives a tween set
// (nnh::StepClock), a cursor on its own clock, blended drawing between steps, seeded sparks (nnh::Random) and a
// checksum line of the whole state every 60 frames (nnh::Checksum): the same lines in the simulator and on the 3DS.
// Touch moves the ship, L slows the world, B stops it for 12 frames, A starts a new run; Y logs the self-check, X
// runs the bench, R the float probe, UP / DOWN the raw / smooth subnormal walk, START quits.
//
// DETERMINISM_DEMO=check|bench|probe|walk starts that at once; DETERMINISM_SHOT=stars|slow|hold sets up a screenshot:
//   DETERMINISM_SHOT=slow NNH_EXIT_AFTER_FRAMES=60 NNH_SCREENSHOT=build/slow.png build/pc-debug/examples/determinism/determinism.exe
// Console test (spec 013): nnh run determinism --script examples/determinism/tests/check.nnhs

#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

#include <nnh/app.hpp>
#include <nnh/checksum.hpp>
#include <nnh/gfx.hpp>
#include <nnh/log.hpp>

#include "determinism_scene.hpp"
#include "self_check.hpp"

NNH_LOG_CHANNEL(example);

namespace {

/// A scene that runs the raw subnormal walk (DETERMINISM_DEMO=walk) and then the smooth one, with nothing else.
class WalkScene : public nnh::Scene {
public:
    void on_enter() override { walk_.start(true); }
    void update() override {
        walk_.update();
        if (!walk_.running() && !second_) {
            second_ = true;
            walk_.start(false);
        }
    }

private:
    SubnormalWalk walk_;
    bool second_ = false;
};

bool demo_is(const char* name) {
    const char* demo = std::getenv("DETERMINISM_DEMO");
    return demo != nullptr && std::strcmp(demo, name) == 0;
}

} // namespace

int main() {
    if (!nnh::init({.title = "NNHGE Determinism"})) return 1;
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(6, 8, 20));
    nnh::gfx::set_clear_color(nnh::Screen::Bottom, nnh::rgb(12, 14, 24));
    if (demo_is("check")) {
        const std::uint32_t sum = determinism_self_check();
        NNH_LOG_INFO(example, "determinism: self-check sum %s", nnh::hex8(sum).text);
        if (sum == kDeterminismGolden) NNH_LOG_INFO(example, "determinism: PASS %s", nnh::hex8(sum).text);
        else NNH_LOG_INFO(example, "determinism: FAIL %s", nnh::hex8(sum).text);
    }
    if (demo_is("walk")) {
        WalkScene walk;
        nnh::run(walk); // until NNH_EXIT_AFTER_FRAMES or the window closes
    } else {
        std::unique_ptr<DeterminismScene> scene(new (std::nothrow) DeterminismScene());
        if (scene != nullptr) nnh::run(*scene); // until START
    }
    nnh::shutdown();
    return 0;
}
