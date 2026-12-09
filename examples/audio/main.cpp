// audio: sound effects, streamed music with an intro and a loop point, crossfades, and the mixer groups (spec 008); a
// speech page with music from memory, a one-at-a-time channel, duck rules and fades (spec 035). Sounds come from
// assets/ (made by make_sounds.py).
//   Mixer page: A jump · B coin · X hit (hold: rapid fire, overlapping) · Y chime (Dialogue group)
//     L / R crossfade to the calm / action track · Up/Down choose a volume · Left/Right change it
//     SELECT pause the effects · a touch on the bottom screen: the speech page · START exit
//   Speech page (speech_scene.hpp): A talk · B cut · X pause the channel · Y click · L back · R bench · SELECT self-check
//     Down: the read-ahead check, then HOME and sleep (suspend_scene.hpp)
//   SELECT + L debug overlay (frame time)
//
// AUDIO_DEMO picks the first page: mixer (default), speech, check (the self-check, then exit), bench, suspend.
// Screenshots (Debug/Development):
//   NNH_EXIT_AFTER_FRAMES=60 NNH_SCREENSHOT=build/audio.png build/pc-debug/examples/audio/audio.exe
//   AUDIO_DEMO=speech NNH_EXIT_AFTER_FRAMES=60 NNH_SCREENSHOT=build/speech.png build/pc-debug/examples/audio/audio.exe
// Test scripts: nnh run audio [--pc] --script examples/audio/tests/speech.nnhs (and bench.nnhs, verify.nnhs; suspend.nnhs on the
// console with --keep-open)

#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>

#include <nnh/app.hpp>
#include <nnh/gfx.hpp>

#include "bench_scene.hpp"
#include "check_scene.hpp"
#include "mixer_scene.hpp"
#include "speech_scene.hpp"
#include "suspend_scene.hpp"

NNH_LOG_CHANNEL(demo);

nnh::Sound load(const char* path) {
    auto result = nnh::load_sound(path);
    if (result) return std::move(result.value());
    NNH_LOG_ERROR(demo, "%s", result.error().message);
    return {};
}

void add_speech_rules() {
    const nnh::Duck music{.level = 0.3f, .attack = 0.15f, .hold = 0.5f, .release = 0.5f};
    const nnh::Duck effects{.level = 0.5f, .attack = 0.15f, .hold = 0.5f, .release = 0.5f};
    if (auto r = nnh::audio::duck_while(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Music, music); !r) {
        NNH_LOG_ERROR(demo, "%s", r.error().message);
    }
    if (auto r = nnh::audio::duck_while(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Effects, effects); !r) {
        NNH_LOG_ERROR(demo, "%s", r.error().message);
    }
}

void remove_speech_rules() {
    nnh::audio::stop_ducking(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Music);
    nnh::audio::stop_ducking(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Effects);
}

namespace {

bool demo_is(const char* name) {
    const char* demo = std::getenv("AUDIO_DEMO");
    return demo != nullptr && std::strcmp(demo, name) == 0;
}

/// Everything on the heap: the 3DS main-thread stack is small.
struct Game {
    Demo demo;
    MixerScene mixer{demo};
    SpeechScene speech{demo};
    CheckScene check;
    BenchScene bench{demo};
    SuspendScene suspend;
};

} // namespace

int main() {
    if (!nnh::init()) return 1; // the window title comes from TITLE in CMakeLists.txt
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(20, 24, 40));
    nnh::gfx::set_clear_color(nnh::Screen::Bottom, nnh::rgb(16, 16, 24));
    {
        auto* game = new (std::nothrow) Game;
        if (game != nullptr) {
            Demo& d = game->demo;
            d.jump = load("sfx/jump");
            d.coin = load("sfx/coin");
            d.hit = load("sfx/hit");
            d.chime = load("sfx/chime");
            d.lines[0] = load("speech/line1");
            d.lines[1] = load("speech/line2");
            d.lines[2] = load("speech/line3");
            d.wind = load("ambience/wind");
            d.mixer = &game->mixer;
            d.speech = &game->speech;
            d.check = &game->check;
            d.bench = &game->bench;
            d.suspend = &game->suspend;
            nnh::Scene* first = demo_is("speech") ? &game->speech
                                : demo_is("check")  ? static_cast<nnh::Scene*>(&game->check)
                                : demo_is("bench")  ? static_cast<nnh::Scene*>(&game->bench)
                                : demo_is("suspend") ? static_cast<nnh::Scene*>(&game->suspend)
                                                    : &game->mixer;
            nnh::run(*first); // until START (or the self-check or bench started alone ends)
        }
        nnh::shutdown(); // the scenes leave the stack before the game's objects go
        delete game;
    }
    return 0;
}
