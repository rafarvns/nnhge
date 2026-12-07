// dialogue: timed lines, letter by letter, with their voices; a cut-in; paged text; a cutscene with letterbox bars,
// advance and skip (spec 036). Voice clips come from assets/voice/ (made by make_sounds.py).
//   Radio page: A next line (the first press shows it whole) · SELECT self-check · R bench
//   Pages page: A whole, then next
//   Cutscene: A next line · START skip (a fade) · then A again
//   SELECT + L debug overlay (frame time)
//
// DIALOGUE_DEMO picks a run: showcase (default), check (the self-check, then exit), bench (then exit).
// DIALOGUE_SHOT picks the first page for a screenshot (Debug/Development):
//   DIALOGUE_SHOT=radio NNH_EXIT_AFTER_FRAMES=100 NNH_SCREENSHOT=build/radio.png build/pc-debug/examples/dialogue/dialogue.exe
//   radio | pages | cutscene
// Test scripts: nnh run dialogue [--pc] --script examples/dialogue/tests/check.nnhs (and bench.nnhs)

#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>

#include <nnh/app.hpp>
#include <nnh/gfx.hpp>

#include "bench_scene.hpp"
#include "check_scene.hpp"
#include "cutscene_scene.hpp"
#include "pages_scene.hpp"
#include "radio_scene.hpp"

namespace {

bool env_is(const char* name, const char* value) {
    const char* v = std::getenv(name);
    return v != nullptr && std::strcmp(v, value) == 0;
}

nnh::Sound load(const char* path) {
    auto result = nnh::load_sound(path);
    if (result) return std::move(result.value());
    NNH_LOG_ERROR(demo, "%s", result.error().message);
    return {};
}

/// Everything on the heap: the 3DS main-thread stack is small.
struct Game {
    explicit Game(bool check_alone, bool bench_alone) : check{demo, check_alone}, bench{demo, bench_alone} {}
    Demo demo;
    LineLog log; // one logger for every page's queue
    RadioScene radio{demo};
    PagesScene pages{demo};
    CutsceneScene cutscene{demo};
    CheckScene check;
    BenchScene bench;
};

} // namespace

int main() {
    if (!nnh::init()) return 1; // the window title comes from TITLE in CMakeLists.txt
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(8, 10, 22));
    nnh::gfx::set_clear_color(nnh::Screen::Bottom, nnh::rgb(14, 14, 20));
    {
        const bool check = env_is("DIALOGUE_DEMO", "check"), bench = env_is("DIALOGUE_DEMO", "bench");
        auto* game = new (std::nothrow) Game(check, bench);
        if (game != nullptr) {
            Demo& d = game->demo;
            const char* clips[kClipCount] = {"voice/radio1", "voice/radio2", "voice/radio3",
                                             "voice/urgent", "voice/pilot", "voice/tower"};
            for (int i = 0; i < kClipCount; ++i) d.clips[i] = load(clips[i]);
            d.radio = &game->radio;
            d.pages = &game->pages;
            d.cutscene = &game->cutscene;
            d.check = &game->check;
            d.bench = &game->bench;
            nnh::Scene* first = check                               ? static_cast<nnh::Scene*>(&game->check)
                                : bench                             ? static_cast<nnh::Scene*>(&game->bench)
                                : env_is("DIALOGUE_SHOT", "pages")    ? static_cast<nnh::Scene*>(&game->pages)
                                : env_is("DIALOGUE_SHOT", "cutscene") ? static_cast<nnh::Scene*>(&game->cutscene)
                                                                      : &game->radio;
            nnh::run(*first); // every scene has left the stack when it returns
        }
        delete game; // the queues' blocks and the clips go back before shutdown() counts what is left
        nnh::shutdown();
    }
    return 0;
}
