// Values of a tween (spec 015 FR-5): packed as floats, interpolated per component, written by pointer or
// setter. Color channels are clamped to 0–255 and rounded to nearest, so overshooting curves never wrap a
// colour.

#include "nnh/gfx.hpp"
#include "nnh/math3d.hpp"
#include "tween/tween_internal.hpp"

namespace nnh::detail {

void (*g_tween_quat_begin)(SlotHot& slot) = nullptr;
void (*g_tween_quat_normalize)(float v[4]) = nullptr;

namespace {

std::uint8_t to_channel(float v) {
    if (!(v > 0.0f)) return 0; // also NaN
    if (v >= 255.0f) return 255;
    return static_cast<std::uint8_t>(static_cast<int>(v + 0.5f));
}

/// The progress of the current loop, mirrored when a yoyo loop plays backwards.
float slot_progress(const SlotHot& s) {
    if (s.duration <= 0) return 1.0f;
    const std::int32_t t = (s.flags & slot_flag::kBackwards) != 0 ? s.duration - s.elapsed : s.elapsed;
    return static_cast<float>(t) / static_cast<float>(s.duration);
}

} // namespace

int tween_components(TweenKind kind) {
    switch (kind) {
    case TweenKind::Float:
        return 1;
    case TweenKind::Vec2:
        return 2;
    case TweenKind::Color:
    case TweenKind::Quat:
        return 4;
    case TweenKind::Vec3:
        return 3;
    case TweenKind::Timer:
    case TweenKind::Sequence:
        break;
    }
    return 0;
}

void tween_pack(TweenKind kind, const void* value, float out[4]) {
    switch (kind) {
    case TweenKind::Float:
        out[0] = *static_cast<const float*>(value);
        break;
    case TweenKind::Vec2: {
        const Vec2& v = *static_cast<const Vec2*>(value);
        out[0] = v.x;
        out[1] = v.y;
        break;
    }
    case TweenKind::Color: {
        const Color& c = *static_cast<const Color*>(value);
        out[0] = c.r;
        out[1] = c.g;
        out[2] = c.b;
        out[3] = c.a;
        break;
    }
    case TweenKind::Vec3: {
        const Vec3& v = *static_cast<const Vec3*>(value);
        out[0] = v.x;
        out[1] = v.y;
        out[2] = v.z;
        break;
    }
    case TweenKind::Quat: {
        const Quat& q = *static_cast<const Quat*>(value);
        out[0] = q.x;
        out[1] = q.y;
        out[2] = q.z;
        out[3] = q.w;
        break;
    }
    case TweenKind::Timer:
    case TweenKind::Sequence:
        break;
    }
}

void tween_write(const SlotHot& s, const float v[4]) {
    float f = v[0];
    Vec2 p{v[0], v[1]};
    Color c{to_channel(v[0]), to_channel(v[1]), to_channel(v[2]), to_channel(v[3])};
    switch (s.kind) {
    case TweenKind::Float:
        if (s.target != nullptr) *static_cast<float*>(s.target) = f;
        else if (s.setter) s.setter(&f);
        break;
    case TweenKind::Vec2:
        if (s.target != nullptr) *static_cast<Vec2*>(s.target) = p;
        else if (s.setter) s.setter(&p);
        break;
    case TweenKind::Color:
        if (s.target != nullptr) *static_cast<Color*>(s.target) = c;
        else if (s.setter) s.setter(&c);
        break;
    case TweenKind::Vec3: {
        const Vec3 v3{v[0], v[1], v[2]};
        if (s.target != nullptr) *static_cast<Vec3*>(s.target) = v3;
        else if (s.setter) s.setter(&v3);
        break;
    }
    case TweenKind::Quat: {
        float n[4] = {v[0], v[1], v[2], v[3]};
        if (g_tween_quat_normalize != nullptr) g_tween_quat_normalize(n);
        const Quat q{n[0], n[1], n[2], n[3]};
        if (s.target != nullptr) *static_cast<Quat*>(s.target) = q;
        else if (s.setter) s.setter(&q);
        break;
    }
    case TweenKind::Timer:
    case TweenKind::Sequence:
        break;
    }
}

void tween_write_current(const SlotHot& s) {
    if (tween_components(s.kind) == 0) return; // timers and sequences have no value
    const float p = slot_progress(s);
    const float e = s.custom != nullptr ? s.custom(p) : ease(s.ease, p);
    float v[4] = {};
    const int n = tween_components(s.kind);
    for (int i = 0; i < n; ++i) {
        v[i] = s.from[i] + (s.to[i] - s.from[i]) * e;
    }
    tween_write(s, v);
}

void tween_begin(SlotHot& s) {
    s.flags |= slot_flag::kStarted;
    if ((s.flags & slot_flag::kHasFrom) == 0 && s.target != nullptr) {
        tween_pack(s.kind, s.target, s.from);
        if ((s.flags & slot_flag::kRelative) != 0 && s.kind != TweenKind::Quat) {
            for (int i = 0; i < tween_components(s.kind); ++i) {
                s.to[i] += s.from[i];
            }
        }
    }
    if (s.kind == TweenKind::Quat && g_tween_quat_begin != nullptr) g_tween_quat_begin(s); // `by`, the short way
}

} // namespace nnh::detail
