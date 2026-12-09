// The stereo readout's state and public calls (nnh/gfx3d.hpp set_hud_zones, stereo_readout; spec 041 FR-12 – FR-14,
// FR-17). Debug/Development only: in Release every call compiles and does nothing, the readout reads zeros.

#include "gfx3d/stereo_readout.hpp"
#include "nnh/assert.hpp"
#include "nnh/build.hpp"

namespace nnh {
namespace detail {
namespace {

struct ReadoutState {
    ReadoutZones zones;
    ReadoutView view;
    ReadoutFrame frame;
    StereoReadout last; ///< its frames and frames_over count since set_hud_zones()
};
ReadoutState g_readout;

} // namespace

void stereo_readout_reset() {
    if constexpr (build::kDevToolsEnabled) g_readout = ReadoutState{};
}

void stereo_readout_mono() {
    if constexpr (!build::kDevToolsEnabled) return;
    StereoReadout r;
    r.frames = g_readout.last.frames;
    r.frames_over = g_readout.last.frames_over;
    g_readout.last = r;
}

bool stereo_readout_begin(const ReadoutView& view) {
    if constexpr (!build::kDevToolsEnabled) return false;
    g_readout.view = view;
    g_readout.frame = ReadoutFrame{};
    return true;
}

void stereo_readout_add(Vec3 view_center, float radius, bool background, int draw) {
    if constexpr (build::kDevToolsEnabled)
        readout_add(g_readout.frame, g_readout.view, g_readout.zones, view_center, radius, background, draw);
}

void stereo_readout_finish() {
    if constexpr (build::kDevToolsEnabled) readout_end(g_readout.frame, g_readout.zones, g_readout.last);
}

bool stereo_readout_line(char* out, int size) {
    if constexpr (!build::kDevToolsEnabled) return false;
    return readout_line(g_readout.last, g_readout.zones.count > 0, out, size);
}

} // namespace detail

void gfx3d::set_hud_zones(Screen screen, const Rect* zones, int count, float threshold) {
    if constexpr (!build::kDevToolsEnabled) {
        (void)screen, (void)zones, (void)count, (void)threshold;
        return;
    }
    NNH_ASSERT(screen == Screen::Top, "gfx3d::set_hud_zones: the top screen only");
    NNH_ASSERT(count >= 0 && count <= detail::kMaxHudZones, "gfx3d::set_hud_zones(%d): 0..%d zones", count,
               detail::kMaxHudZones);
    NNH_ASSERT(count == 0 || zones != nullptr, "gfx3d::set_hud_zones: no zones given");
    if (screen != Screen::Top) return;
    detail::ReadoutZones& z = detail::g_readout.zones;
    z.count = zones == nullptr || count < 0 ? 0 : (count > detail::kMaxHudZones ? detail::kMaxHudZones : count);
    for (int i = 0; i < z.count; ++i) z.rects[i] = zones[i];
    z.threshold = threshold > 0.0f ? threshold : 0.0f;
    detail::g_readout.last.frames = detail::g_readout.last.frames_over = 0;
}

StereoReadout gfx3d::stereo_readout() {
    if constexpr (!build::kDevToolsEnabled) return {};
    return detail::g_readout.last;
}

} // namespace nnh
