// The example's shared parts (demo.hpp).

#include "demo.hpp"

#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/transition.hpp>

NNH_LOG_CHANNEL(demo);

namespace {

const char* page_of(std::uint32_t tag) {
    return tag == kTagRadio ? "radio" : tag == kTagPages ? "pages" : tag == kTagCutscene ? "cutscene" : "queue";
}

} // namespace

const char* end_name(nnh::LineEnd why) {
    switch (why) {
    case nnh::LineEnd::Finished: return "finished";
    case nnh::LineEnd::Advanced: return "advanced";
    case nnh::LineEnd::Cut: return "cut";
    case nnh::LineEnd::Cleared: return "cleared";
    }
    return "?";
}

LineLog::LineLog() {
    started_ = nnh::events::subscribe<nnh::DialogueLineStarted>([](const nnh::DialogueLineStarted& e) {
        NNH_LOG_INFO(demo, "%s: line %u started", page_of(e.tag), static_cast<unsigned>(e.id));
    });
    ended_ = nnh::events::subscribe<nnh::DialogueLineEnded>([](const nnh::DialogueLineEnded& e) {
        NNH_LOG_INFO(demo, "%s: line %u ended (%s)", page_of(e.tag), static_cast<unsigned>(e.id), end_name(e.reason));
    });
    idle_ = nnh::events::subscribe<nnh::DialogueIdle>(
        [](const nnh::DialogueIdle& e) { NNH_LOG_INFO(demo, "%s: idle", page_of(e.tag)); });
}

void draw_stars(nnh::Screen screen, int frame, int speed) {
    const int w = nnh::screen_width(screen);
    std::uint32_t seed = 0x9E3779B9u;
    for (int i = 0; i < 48; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const int x0 = static_cast<int>(seed % static_cast<std::uint32_t>(w));
        const int y = static_cast<int>((seed >> 12) % 240u);
        const int depth = 1 + static_cast<int>((seed >> 24) % 3u);
        const int x = ((x0 - frame * speed * depth / 2) % w + w) % w;
        const auto shade = static_cast<std::uint8_t>(80 + depth * 55);
        nnh::gfx::fill_rect(screen, {static_cast<float>(x), static_cast<float>(y), static_cast<float>(depth), 1.0f},
                            nnh::rgb(shade, shade, shade));
    }
}

bool demo_switch(Demo& demo) {
    if (nnh::transition::running()) return false;
    nnh::Scene* to = nnh::input::pressed(nnh::Button::Select) ? demo.check
                     : nnh::input::pressed(nnh::Button::R) ? demo.bench
                                                             : nullptr;
    if (to == nullptr) return false;
    nnh::scenes::replace(*to);
    return true;
}
