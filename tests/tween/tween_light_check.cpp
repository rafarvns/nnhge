// Compile check (spec 042 FR-12, AC-7): <nnh/tween.hpp> alone does not bring the 3D math header. It only
// forward-declares nnh::Vec3 and nnh::Quat, so this file can complete them itself: a redefinition error if the tween
// header included <nnh/math3d.hpp>. Built with the tests.

#include "nnh/tween.hpp"

namespace nnh {
struct Vec3 {
    int light_check = 0;
};
struct Quat {
    int light_check = 0;
};
} // namespace nnh

namespace tween_light_check {

int uses_a_float_tween() {
    nnh::TweenSet set({.tweens = 1});
    float x = 0;
    set.to(&x, 1.0f, nnh::Frames{2});
    return nnh::Vec3{}.light_check + nnh::Quat{}.light_check;
}

} // namespace tween_light_check
