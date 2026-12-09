// blend for Vec3, Quat and Transform3D, and Stepped<T> with 3D types (spec 037 FR-11; T5.1).

#include "nnh/logic3d.hpp"
#include "nnh/step_clock.hpp"
#include "test.hpp"

#include <cmath>

using nnh::Quat;
using nnh::Transform3D;
using nnh::Vec3;

namespace {
float norm(Quat q) { return std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); }
} // namespace

NNH_TEST(blend_vec3_lies_between) {
    CHECK(nnh::blend(Vec3{0, 10, -4}, Vec3{8, 20, 4}, 0.25f) == (Vec3{2, 12.5f, -2}));
    CHECK(nnh::blend(Vec3{1, 2, 3}, Vec3{9, 9, 9}, 0.0f) == (Vec3{1, 2, 3}));
}

NNH_TEST(blend_quat_short_way_unit_length) {
    const Quat a = nnh::quat_axis_angle({0, 1, 0}, 0.2f);
    const Quat b = nnh::quat_axis_angle({0, 1, 0}, 1.0f);
    const Quat minus_b{-b.x, -b.y, -b.z, -b.w}; // the same rotation, the other sign: the long way if not handled
    for (int i = 0; i <= 10; ++i) {
        const float alpha = static_cast<float>(i) / 10.0f;
        const Quat q = nnh::blend(a, b, alpha);
        const Quat r = nnh::blend(a, minus_b, alpha);
        CHECK(std::fabs(norm(q) - 1.0f) < 1e-6f);
        CHECK(std::fabs(norm(r) - 1.0f) < 1e-6f);
        // Both give the same rotation (q and -q are one rotation), between the two angles: about +y by 0.2..1.0 rad.
        const float angle = 2.0f * std::atan2(q.y, q.w);
        CHECK(angle >= 0.2f - 1e-5f && angle <= 1.0f + 1e-5f);
        CHECK(std::fabs(std::fabs(q.x * r.x + q.y * r.y + q.z * r.z + q.w * r.w) - 1.0f) < 1e-6f);
    }
    const Quat same = nnh::blend(a, b, 0.5f);
    const Quat rule = nnh::nlerp(a, b, 0.5f); // the engine's rule, bit for bit
    CHECK(same == rule);
}

NNH_TEST(stepped_transform3d) {
    Transform3D a, b;
    a.position = {0, 0, 0};
    b.position = {4, 8, -2};
    b.scale = {3, 3, 3};
    b.rotation = nnh::quat_axis_angle({0, 0, 1}, 0.8f);
    nnh::Stepped<Transform3D> pair;
    pair.set(a);
    pair.step(b);
    const Transform3D half = pair.at(0.5f);
    CHECK(half.position == (Vec3{2, 4, -1}));
    CHECK(half.scale == (Vec3{2, 2, 2}));
    CHECK(half.rotation == nnh::nlerp(a.rotation, b.rotation, 0.5f));
    nnh::Stepped<Vec3> p;
    p.set({1, 1, 1});
    p.step({3, 5, 7});
    CHECK(p.at(0.5f) == (Vec3{2, 3, 4}));
    nnh::Stepped<Quat> q;
    q.set(a.rotation);
    q.step(b.rotation);
    CHECK(q.at(0.5f) == half.rotation);
}
