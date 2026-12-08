// The rail example's self-check (see self_check.hpp). Ten operations per round, 5,000 rounds: a position, a frame, a
// cursor step, a ray against the sphere view, a segment against it, a sphere cast, a ray against a box, a ray against a
// plane, an overlap pair, and a tween step (or, every 50th round, a windowed nearest-point query in its place).
// -ffp-contract=off (CMakeLists.txt): the same bits everywhere.

#include "self_check.hpp"

#include <nnh/checksum.hpp>
#include <nnh/collision3d.hpp>
#include <nnh/curve.hpp>
#include <nnh/profile.hpp>
#include <nnh/random.hpp>
#include <nnh/time.hpp>
#include <nnh/tween.hpp>

namespace {

constexpr nnh::Vec3 kPoints[] = {{0, 0, 0},     {0, 1, -30},    {12, 3, -55},  {14, 3, -56.2f}, {40, 6, -80},
                                 {44, 9, -120}, {20, 12, -150}, {-10, 8, -160}, {-30, 4, -130}, {-28, 2, -90}};
constexpr nnh::SpeedStretch kStretches[] = {{0, 10, 0}, {60, 4, 3}, {140, 16, 5}};

void feed(nnh::Checksum& sum, nnh::Vec3 v) { sum.add(v.x).add(v.y).add(v.z); }
void feed(nnh::Checksum& sum, nnh::Quat q) { sum.add(q.x).add(q.y).add(q.z).add(q.w); }
void feed(nnh::Checksum& sum, bool hit, const nnh::collision::Hit3& h) {
    sum.add(hit);
    if (hit) sum.add(h.distance).add(h.fraction).add(h.index).add(h.inside), feed(sum, h.point), feed(sum, h.normal);
}

alignas(4) unsigned char g_storage[8192];

} // namespace

RailCheck rail_self_check() {
    namespace col = nnh::collision;
    RailCheck out;
    // Made first: the curve in our own storage, the loop on the engine's heap, the tween set.
    nnh::Result<nnh::Curve3> open = nnh::Curve3::create_in({.points = kPoints, .count = 10}, g_storage, sizeof g_storage);
    nnh::Result<nnh::Curve3> loop = nnh::Curve3::create({.points = kPoints + 2, .count = 6, .closed = true});
    nnh::TweenSet tweens({.tweens = 4});
    if (!open || !loop) return out;
    const nnh::Curve3& rail = open.value();
    nnh::Random rng{42};
    col::Layers layers[24];
    nnh::Sphere spheres[24];
    for (int i = 0; i < 24; ++i) {
        spheres[i] = {rail.position_at(rail.length() * float(i) / 24.0f) + nnh::Vec3{rng.range(-3.0f, 3.0f), 0, 0},
                      rng.range(0.5f, 2.5f)};
        layers[i] = col::layer(i % 3);
    }
    const col::SphereView view = col::sphere_view(spheres, layers, 24);
    const nnh::Aabb3 box{{-5, -2, -70}, {5, 6, -60}};
    const nnh::Plane ground{{0, 1, 0}, -1};
    nnh::Vec3 door{};
    nnh::Quat turret{};
    tweens.to(&door, nnh::Vec3{3, 7, -11}, nnh::Frames{37}, {.ease = nnh::Ease::CubicInOut, .loops = nnh::kForever,
                                                              .loop_mode = nnh::LoopMode::Yoyo});
    tweens.to(&turret, nnh::quat_axis_angle({0.3f, 1, 0.2f}, 2.9f), nnh::Frames{23},
              {.ease = nnh::Ease::BackOut, .loops = nnh::kForever, .loop_mode = nnh::LoopMode::Yoyo});
    nnh::CurveCursor cursor{8.0f, nnh::CurveEnd::Bounce};
    cursor.set_profile({kStretches, 3});

    nnh::Checksum sum;
    const std::uint64_t news = nnh::profile::new_calls();
    for (int round = 0; round < kRailOperations / 10; ++round) {
        const float d = rng.range(-10.0f, rail.length() + 10.0f);
        feed(sum, rail.position_at(d));
        const nnh::CurveFrame f = (round & 1) != 0 ? rail.frame_at(d) : loop.value().frame_at(d * 0.75f);
        feed(sum, f.forward);
        feed(sum, f.up);
        cursor.advance(rail);
        sum.add(cursor.distance()).add(cursor.speed()).add(cursor.reached_end());
        const nnh::Ray3 ray{f.position + f.up * rng.range(-1.0f, 1.0f), f.forward};
        col::Hit3 h;
        feed(sum, col::raycast(ray, 80.0f, view, h, {.mask = col::layer(round % 3) | col::layer(1)}), h);
        const nnh::Vec3 to = f.position + f.forward * rng.range(0.0f, 12.0f);
        feed(sum, col::segment_cast(f.position, to, view, h), h);
        feed(sum, col::sphere_cast({f.position, 0.4f}, to, view, h, {.ignore = round % 24}), h);
        feed(sum, col::raycast(ray, 200.0f, box, h), h);
        feed(sum, col::raycast(ray, 200.0f, ground, h), h);
        sum.add(col::overlaps(nnh::Sphere{f.position, 1.5f}, box)).add(col::overlaps(spheres[round % 24], box));
        if (round % 50 == 0) {
            sum.add(rail.nearest(to, d, 6.0f));
        } else {
            tweens.update();
            feed(sum, door);
            feed(sum, turret);
        }
        out.operations += 10;
    }
    out.new_calls = nnh::profile::new_calls() - news;
    out.sum = sum.value();
    return out;
}
