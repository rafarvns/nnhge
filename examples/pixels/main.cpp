// pixels: textures made and changed in code (spec 039, D69). A star field whose stars each sample their own texel of an
// 8 × 8 texture rewritten every frame, and a 64 × 64 minimap redrawn on a timer — no file per state.
//   Showcase: Y the check page · X the bench · START exit (B goes back from a page)
//   Check: for 60 frames a texture is drawn (as a sprite and as a cube's material) and then changed in the same frame,
//   so the frame must show the new pixels; for 60 more the same pictures come from textures made at load; then the
//   self-check sum. tests/check.nnhs compares a frame of each half (expect-same-picture).
//   Bench: 600 frames of an 8 × 8 update and a 64 × 64 update; their costs (judged in Development: 60 Hz).
//
// PIXELS_DEMO picks a run: showcase (default), check (the check, then exit), bench (then exit).
// Screenshots (Debug/Development): PIXELS_DEMO=check NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/pixels.png \
//   build/pc-debug/examples/pixels/pixels.exe
// Test scripts: nnh run pixels [--pc] --script examples/pixels/tests/check.nnhs (and bench.nnhs)

#include <cstdlib>
#include <cstring>
#include <new>

#include <nnh/app.hpp>
#include <nnh/gfx.hpp>
#include <nnh/gfx3d.hpp>
#include <nnh/input.hpp>

#include "pixels.hpp"

NNH_LOG_CHANNEL(demo);

namespace {

bool env_is(const char* name, const char* value) {
    const char* v = std::getenv(name);
    return v != nullptr && std::strcmp(v, value) == 0;
}

void open(Pixels& p, Page page) {
    p.page = page;
    p.page_frame = 0;
}

} // namespace

int main() {
    nnh::AppConfig config;
    config.gfx.max_draws_3d = 8; // the check page's cubes
    if (!nnh::init(config)) return 1; // the window title comes from TITLE in CMakeLists.txt
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(6, 8, 20));
    nnh::gfx::set_clear_color(nnh::Screen::Bottom, nnh::rgb(14, 16, 22));
    nnh::Camera3D camera;
    camera.position = {0, 0, 6};
    auto* p = new (std::nothrow) Pixels;
    if (p != nullptr && pixels_load(*p)) {
        p->alone = env_is("PIXELS_DEMO", "check") || env_is("PIXELS_DEMO", "bench");
        if (env_is("PIXELS_DEMO", "check")) open(*p, Page::Check);
        if (env_is("PIXELS_DEMO", "bench")) open(*p, Page::Bench);
        while (nnh::frame()) {
            nnh::gfx3d::set_camera(nnh::Screen::Top, camera);
            if (p->page == Page::Showcase) {
                if (nnh::input::pressed(nnh::Button::Start)) break;
                if (nnh::input::pressed(nnh::Button::Y)) open(*p, Page::Check);
                if (nnh::input::pressed(nnh::Button::X)) open(*p, Page::Bench);
            } else if (nnh::input::pressed(nnh::Button::B)) {
                open(*p, Page::Showcase);
            }
            bool going = true;
            switch (p->page) {
            case Page::Showcase: showcase_frame(*p); break;
            case Page::Check: going = check_frame(*p); break;
            case Page::Bench: going = bench_frame(*p); break;
            }
            if (going) continue;
            if (p->alone) break;
            open(*p, Page::Showcase);
        }
    }
    delete p; // the textures and meshes go back before shutdown() counts what is left
    nnh::shutdown();
    return 0;
}
