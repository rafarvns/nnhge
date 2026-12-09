// The overlay's Frame page (spec 038 FR-11, D71): the previous frame's parts as a bar over one display slot, the lost
// slots and stalls since the page was opened, operator new calls in the last frame, memory per region (VRAM with the
// engine's targets) and the headroom probe's state. Drawn into the debug pass by debug/overlay_pages.cpp, Debug/
// Development only. Tests: tests/debug/test_frame_page.cpp.

#include "measure/frame_page.hpp"

#include <cstdio>

#include "debug/dev_tools.hpp"
#include "nnh/debug.hpp"
#include "nnh/memory.hpp"
#include "nnh/profile.hpp"

namespace nnh::detail {
namespace {

profile::FrameMeter g_since_open; // the meter of the page while it is shown
constexpr int kBarWidth = 300;    // one display slot
constexpr int kBarHeight = 12;

double ms(Duration d) { return static_cast<double>(d.ns) / 1e6; }

void text(int x, int y, const char* t, Color c = colors::white) { debug_record_text(Screen::Bottom, x, y, t, c); }

/// One part of the bar from `x` (pixels of a slot); @return the next x.
int segment(int x, int y, Duration part, Color c) {
    int w = static_cast<int>(part.ns * kBarWidth / profile::kDisplaySlot.ns);
    if (x + w > 4 + 2 * kBarWidth) w = 4 + 2 * kBarWidth - x; // at most two slots wide (the screen's edge)
    if (w > 0) debug_record_rect(Screen::Bottom, x, y, w, kBarHeight, c);
    return x + (w > 0 ? w : 0);
}

} // namespace

void frame_page_opened() {
    g_since_open.start();
    g_since_open.skip(1); // the first draw reads the frame before the page opened
}

const profile::MeterCounts& frame_page_counts() { return g_since_open.counts(); }

void frame_page_draw(bool count_frame) {
    if (count_frame) g_since_open.update();
    const int line = kFontLineHeight;
    char t[96];
    int y = 2;
    text(4, y, "Frame", colors::yellow);
    y += line + 2;
    const profile::FrameParts p = profile::frame_parts();
    std::snprintf(t, sizeof t, "%.2f ms of %.2f (one slot)", ms(p.total()), ms(profile::kDisplaySlot));
    text(4, y, t);
    y += line;
    const Color game = rgba(80, 200, 120, 230), submit = rgba(90, 150, 240, 230), engine = rgba(200, 200, 90, 230);
    const Color gpu = rgba(240, 120, 60, 230), idle = rgba(90, 90, 100, 230), load = rgba(200, 90, 200, 230);
    int x = 4;
    x = segment(x, y, p.game, game);
    x = segment(x, y, p.load, load);
    x = segment(x, y, p.submit, submit);
    x = segment(x, y, p.engine, engine);
    if (p.gpu_measured) {
        x = segment(x, y, p.gpu_wait, gpu);
        segment(x, y, p.idle, idle);
    } else {
        segment(x, y, p.wait, idle);
    }
    debug_record_rect(Screen::Bottom, 4 + kBarWidth, y - 2, 1, kBarHeight + 4, colors::white); // the slot's end
    y += kBarHeight + 4;
    std::snprintf(t, sizeof t, "game %.2f  load %.2f  submit %.2f", ms(p.game), ms(p.load), ms(p.submit));
    text(4, y, t, game);
    y += line;
    std::snprintf(t, sizeof t, "engine %.2f  wait %.2f", ms(p.engine), ms(p.wait));
    text(4, y, t, engine);
    y += line;
    if (p.gpu_measured) {
        std::snprintf(t, sizeof t, "gpu %.2f: waited %.2f, idle %.2f", ms(p.gpu), ms(p.gpu_wait), ms(p.idle));
        text(4, y, t, gpu);
    } else {
        text(4, y, "gpu: not measured here", colors::gray);
    }
    y += line + 4;
    const profile::MeterCounts& c = g_since_open.counts();
    std::snprintf(t, sizeof t, "opened: %d frames %d lost %d stalls", c.frames, c.slots_lost, c.stalls);
    text(4, y, t, c.slots_lost > 0 ? colors::red : colors::white);
    y += line;
    if (profile::counting_new()) {
        std::snprintf(t, sizeof t, "new: %u last frame", static_cast<unsigned>(profile::new_calls_last_frame()));
        text(4, y, t, profile::new_calls_last_frame() > 0 ? colors::yellow : colors::white);
    } else {
        text(4, y, "new: not counted (COUNT_NEW)", colors::gray);
    }
    y += line + 4;
    for (int r = 0; r < kMemRegionCount; ++r) {
        const auto region = static_cast<MemRegion>(r);
        const double used = static_cast<double>(mem::region_stats(region).bytes) / 1048576.0;
        const std::size_t capacity = mem::region_capacity(region);
        if (capacity != 0)
            std::snprintf(t, sizeof t, "%-6s %6.2f / %6.2f MB", mem::region_name(region), used,
                          static_cast<double>(capacity) / 1048576.0);
        else
            std::snprintf(t, sizeof t, "%-6s %6.2f MB", mem::region_name(region), used);
        text(4, y, t);
        y += line;
    }
    std::snprintf(t, sizeof t, "  targets %.2f MB (in vram)",
                  static_cast<double>(mem::tag_stats(mem::engine_targets_tag()).bytes) / 1048576.0);
    text(4, y, t, colors::gray);
    y += line + 4;
    char probe[profile::kMeterLineChars];
    profile::format(probe, sizeof probe, profile::headroom_result());
    text(4, y, probe, colors::gray);
}

} // namespace nnh::detail
