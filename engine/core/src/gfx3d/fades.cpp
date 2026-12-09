// Spec 040 fades (fades.hpp): the linear pairs and the bite tests. -ffp-contract=off: the same bits everywhere.

#include "gfx3d/fades.hpp"

namespace nnh::detail {

void near_fade_pair(float near_plane, float near_fade, float out[2]) {
    out[0] = -1.0f / near_fade;
    out[1] = -near_plane / near_fade;
}

void far_fade_pair(float start, float end, float out[2]) {
    const float span = end - start;
    out[0] = 1.0f / span;
    out[1] = end / span;
}

bool near_fade_bites(float near_plane, float near_fade, float depth, float radius) {
    return depth - radius < near_plane + near_fade;
}

bool far_fade_bites(float start, float end, float depth, float radius) {
    (void)end;
    return depth + radius > start;
}

bool record_fades(const DrawRecord& r, float near_plane, float depth, float radius, float out[4],
                  const ComfortPair& comfort) {
    out[0] = 0, out[1] = 1, out[2] = 0, out[3] = 1;
    bool on = false;
    // Spec 041: the comfort fade (alpha 0 at the cut, 1 at `full`) unless the record's own near fade ends farther.
    const float span = comfort.full - comfort.cut;
    const bool own_farther = r.near_fade > 0.0f && near_plane + r.near_fade >= comfort.full;
    if (comfort.cut > 0.0f && span > 0.0f && !own_farther && near_fade_bites(comfort.cut, span, depth, radius)) {
        near_fade_pair(comfort.cut, span, out);
        on = true;
    } else if (r.near_fade > 0.0f && near_fade_bites(near_plane, r.near_fade, depth, radius)) {
        near_fade_pair(near_plane, r.near_fade, out);
        on = true;
    }
    if (r.fade_end > r.fade_start && far_fade_bites(r.fade_start, r.fade_end, depth, radius)) {
        far_fade_pair(r.fade_start, r.fade_end, out + 2);
        on = true;
    }
    return on;
}

} // namespace nnh::detail
