// The stereo readout's pure core (stereo_readout.hpp, spec 041 FR-12 – FR-14, Q6): spheres → parallaxes, zones, the
// frame's end, the overlay line. -ffp-contract=off.

#include "gfx3d/stereo_readout.hpp"

#include <cstdio>

#include "gfx3d/gfx3d_state.hpp"

namespace nnh::detail {
namespace {

constexpr float kWidth = 400.0f, kHeight = 240.0f;

bool overlaps(const Rect& z, float x0, float y0, float x1, float y1) {
    return x0 < z.x + z.w && x1 > z.x && y0 < z.y + z.h && y1 > z.y;
}

} // namespace

ReadoutView readout_view(const Camera3D& camera, float slider) {
    ReadoutView v;
    v.frame = stereo_frame(camera, slider);
    const ComfortPair comfort = comfort_pair(camera, slider);
    v.cut = comfort.cut > camera.near_plane ? comfort.cut : camera.near_plane;
    const Mat4 p = camera_projection(camera);
    v.p0 = p.m[0];
    v.p5 = p.m[5];
    return v;
}

void readout_add(ReadoutFrame& f, const ReadoutView& v, const ReadoutZones& zones, Vec3 c, float radius,
                 bool background, int draw) {
    const float centre = -c.z;
    float near_p = 0, far_p = 0;
    bool reaches_cut = false;
    if (background) {
        near_p = far_p = frame_infinity(v.frame);
    } else {
        const float far_d = centre + radius;
        if (far_d < v.cut) return; // wholly nearer than the cut: nothing of it is drawn
        float near_d = centre - radius;
        reaches_cut = near_d <= v.cut;
        if (reaches_cut) near_d = v.cut;
        near_p = frame_parallax(v.frame, near_d);
        far_p = frame_parallax(v.frame, far_d);
    }
    if (!f.any || near_p < f.nearest) f.nearest = near_p, f.nearest_draw = draw;
    if (!f.any || far_p > f.farthest) f.farthest = far_p, f.farthest_draw = draw;
    f.any = true;
    if (zones.count == 0 || background || !(near_p < 0.0f) || (f.under_zone && near_p >= f.zone_nearest)) return;
    // The sphere's screen rectangle at its nearest depth (the whole screen when it reaches the cut), widened by half its
    // parallax: each eye sees it that far to one side of the centre picture.
    float x0 = 0, y0 = 0, x1 = kWidth, y1 = kHeight;
    if (!reaches_cut) {
        const float near_d = centre - radius;
        const float px = (1.0f + v.p0 * c.x / centre) * (0.5f * kWidth);
        const float py = (1.0f - v.p5 * c.y / centre) * (0.5f * kHeight);
        const float r = radius * v.p5 * (0.5f * kHeight) / near_d;
        const float eye = -0.5f * near_p;
        x0 = px - r - eye, x1 = px + r + eye, y0 = py - r, y1 = py + r;
    }
    for (int i = 0; i < zones.count; ++i) {
        if (!overlaps(zones.rects[i], x0, y0, x1, y1)) continue;
        f.under_zone = true;
        f.zone_nearest = near_p;
        f.zone_draw = draw;
        return;
    }
}

void readout_end(const ReadoutFrame& f, const ReadoutZones& zones, StereoReadout& out) {
    out.stereo = true;
    out.nearest = f.nearest;
    out.farthest = f.farthest;
    out.nearest_draw = f.nearest_draw;
    out.farthest_draw = f.farthest_draw;
    out.under_zone = f.under_zone;
    out.zone_nearest = f.zone_nearest;
    out.zone_draw = f.zone_draw;
    ++out.frames;
    if (f.under_zone && f.zone_nearest < -zones.threshold) ++out.frames_over;
}

bool readout_line(const StereoReadout& r, bool zones, char* out, int size) {
    if (!r.stereo || size <= 0) return false;
    int n = std::snprintf(out, static_cast<std::size_t>(size), "stereo %+.1f#%d %+.1f#%d",
                          static_cast<double>(r.nearest), r.nearest_draw, static_cast<double>(r.farthest),
                          r.farthest_draw);
    if (zones && n > 0 && n < size)
        std::snprintf(out + n, static_cast<std::size_t>(size - n), " hud %+.1f %d/%d",
                      static_cast<double>(r.under_zone ? r.zone_nearest : 0.0f), r.frames_over, r.frames);
    return true;
}

} // namespace nnh::detail
