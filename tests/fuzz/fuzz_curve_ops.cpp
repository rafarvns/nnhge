// Fuzz target of curves and cursors (spec 042 T2.4, constitution X). Byte 0: the point count (low 6 bits, so 0..63
// with refusals below 4), bit 6 closed, bit 7 bounded. Byte 1: samples per segment (any value; refusals outside 8..64).
// Then the points: bounded = three int16 each, in 1/32 units (±1024: inside the documented range), raw = three float
// bit patterns (NaN, infinities, huge values: only "no crash"). The rest: 5-byte operations (an op byte and a float).

#include "fuzz_curve_ops.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "nnh/curve.hpp"

namespace nnh::fuzz {
namespace {

alignas(4) unsigned char g_storage[64 * 1024];

bool finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
void require(bool ok) {
    if (!ok) std::abort();
}

float take_float(const std::uint8_t* p) {
    float f;
    std::memcpy(&f, p, 4);
    return f;
}

} // namespace

int curve_ops_target(const std::uint8_t* data, std::size_t size) {
    if (size < 2) return 0;
    const int count = data[0] & 0x3F;
    const bool closed = (data[0] & 0x40) != 0, bounded = (data[0] & 0x80) != 0;
    const int samples = data[1];
    const std::size_t per_point = bounded ? 6 : 12;
    std::size_t at = 2;
    Vec3 points[64];
    int made = 0;
    for (; made < count && at + per_point <= size; ++made, at += per_point) {
        if (bounded) {
            std::int16_t c[3];
            std::memcpy(c, data + at, 6);
            points[made] = {c[0] / 32.0f, c[1] / 32.0f, c[2] / 32.0f};
        } else {
            points[made] = {take_float(data + at), take_float(data + at + 4), take_float(data + at + 8)};
        }
    }
    const CurveDesc desc{.points = points, .count = made, .closed = closed, .samples_per_segment = samples};
    Result<Curve3> r = (data[0] & 1) != 0 ? Curve3::create_in(desc, g_storage, sizeof g_storage) : Curve3::create(desc);
    if (!r) return 0;
    const Curve3& c = r.value();
    require(c.valid() && c.length() >= 0.0f);
    const bool check = bounded;
    if (check) require(std::isfinite(c.length()));
    SpeedStretch stretches[3] = {{0, 30, 0}, {c.length() * 0.3f, 4, 20}, {c.length() * 0.6f, 50, 90}};
    CurveCursor cursor{12.0f, static_cast<CurveEnd>(data[1] % 3)};
    if (check) cursor.set_profile({stretches, 3});
    int nearest_calls = 0;
    for (; at + 5 <= size; at += 5) {
        const float x = take_float(data + at + 1);
        switch (data[at] % 8) {
        case 0: {
            const Vec3 p = c.position_at(x);
            if (check) require(finite(p));
            break;
        }
        case 1: {
            const CurveFrame f = c.frame_at(x);
            if (check) require(finite(f.position) && finite(f.forward) && finite(f.up) && finite(f.right));
            break;
        }
        case 2: {
            const Vec3 p = c.position_at_param(x), t = c.tangent_at_param(x);
            const float d = c.distance_at_param(x), u = c.param_at(x);
            if (check) require(finite(p) && finite(t) && std::isfinite(d) && std::isfinite(u));
            break;
        }
        case 3:
            if (++nearest_calls <= 4) { // O(samples): a few per input
                const float d = c.nearest(c.position_at(x) + Vec3{1, 2, 3});
                if (check) require(std::isfinite(d) && d >= 0.0f && d <= c.length());
            }
            break;
        case 4:
            if (++nearest_calls <= 4) {
                const float d = c.nearest(Vec3{x, -x, 0.5f * x}, x, 3.0f);
                if (check) require(std::isfinite(d));
            }
            break;
        case 5:
            cursor.set_distance(x);
            break;
        case 6:
            cursor.set_speed(x);
            break;
        default:
            for (int i = 0; i < 4; ++i) cursor.advance(c);
            if (check) require(std::isfinite(cursor.distance()) && finite(cursor.frame(c).position));
            break;
        }
    }
    return 0;
}

} // namespace nnh::fuzz
