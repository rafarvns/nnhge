// The Quat tween's rules (spec 042 FR-12, D73), linked only when a game starts a Quat tween (tween_use_quat() is
// called from the Quat templates of <nnh/tween.hpp>): `by` is the rotation delta × start, the end is flipped to the
// start's hemisphere (the short way), and every written value is normalised (an eased nlerp). -ffp-contract=off.

#include "math3d/math3d_internal.hpp"
#include "nnh/math3d.hpp"
#include "tween/tween_internal.hpp"

namespace nnh::detail {
namespace {

void quat_begin(SlotHot& s) {
    const Quat from{s.from[0], s.from[1], s.from[2], s.from[3]};
    if ((s.flags & slot_flag::kRelative) != 0 && (s.flags & slot_flag::kHasFrom) == 0) {
        const Quat end = Quat{s.to[0], s.to[1], s.to[2], s.to[3]} * from; // the delta applied after the start
        s.to[0] = end.x;
        s.to[1] = end.y;
        s.to[2] = end.z;
        s.to[3] = end.w;
    }
    const float d = ((s.from[0] * s.to[0] + s.from[1] * s.to[1]) + s.from[2] * s.to[2]) + s.from[3] * s.to[3];
    if (d < 0.0f) { // the other hemisphere: −q is the same rotation, the short way from here
        for (float& c : s.to) c = -c;
    }
}

void quat_normalize(float v[4]) {
    const float n2 = ((v[0] * v[0] + v[1] * v[1]) + v[2] * v[2]) + v[3] * v[3];
    if (!usable(n2)) { // a zero or broken value: the identity
        v[0] = v[1] = v[2] = 0.0f;
        v[3] = 1.0f;
        return;
    }
    const float n = sqrt_ieee(n2);
    for (int i = 0; i < 4; ++i) v[i] = v[i] / n;
}

} // namespace

void tween_use_quat() {
    g_tween_quat_begin = quat_begin;
    g_tween_quat_normalize = quat_normalize;
}

} // namespace nnh::detail
