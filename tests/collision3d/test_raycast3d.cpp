// Rays against spheres, boxes and planes (spec 042 FR-9, FR-10, FR-7; T3.2, AC-5): tangent, inside, parallel, behind,
// the maximum, box edges and corners, a zero direction, and a golden table of hit distances, bit for bit, plain and
// under flush-to-zero.

#include <cmath>
#include <cstdio>
#include <limits>

#include "nnh/checksum.hpp"
#include "nnh/collision3d.hpp"
#include "nnh/floats.hpp"
#include "test.hpp"

using nnh::Aabb3;
using nnh::Plane;
using nnh::Ray3;
using nnh::Sphere;
using nnh::Vec3;
namespace col = nnh::collision;

NNH_TEST(raycast3d_tangent_hits) {
    col::Hit3 h;
    CHECK(col::raycast(Ray3{{-5, 1, 0}, {1, 0, 0}}, 100, Sphere{{0, 0, 0}, 1}, h)); // grazes the top
    CHECK(h.distance == 5.0f && h.point == (Vec3{0, 1, 0}) && h.normal == (Vec3{0, 1, 0}) && !h.inside);
    CHECK(!col::raycast(Ray3{{-5, 1.0001f, 0}, {1, 0, 0}}, 100, Sphere{{0, 0, 0}, 1}, h));
    // Along a box's edge (closed slabs).
    CHECK(col::raycast(Ray3{{-5, 1, 1}, {1, 0, 0}}, 100, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h));
    CHECK(h.distance == 4.0f && h.normal == (Vec3{-1, 0, 0}) && h.point == (Vec3{-1, 1, 1}));
}

NNH_TEST(raycast3d_inside_hits_at_zero) {
    col::Hit3 h;
    CHECK(col::raycast(Ray3{{0.2f, 0, 0}, {1, 0, 0}}, 10, Sphere{{0, 0, 0}, 1}, h));
    CHECK(h.inside && h.distance == 0.0f && h.fraction == 0.0f && h.normal == Vec3{} && h.point == (Vec3{0.2f, 0, 0}));
    CHECK(col::raycast(Ray3{{1, 0, 0}, {1, 0, 0}}, 10, Sphere{{0, 0, 0}, 1}, h)); // on the surface, going out
    CHECK(h.inside);
    CHECK(col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, 10, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h));
    CHECK(h.inside && h.distance == 0.0f);
    CHECK(col::raycast(Ray3{{1, 0, 0}, {1, 0, 0}}, 10, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h)); // on a face
    CHECK(h.inside);
    // On a plane, crossing it: distance 0, the normal facing the ray.
    CHECK(col::raycast(Ray3{{3, 0, 4}, {0, -1, 0}}, 10, Plane{{0, 1, 0}, 0}, h));
    CHECK(h.distance == 0.0f && h.normal == (Vec3{0, 1, 0}) && !h.inside);
}

NNH_TEST(raycast3d_parallel_misses) {
    col::Hit3 h;
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {1, 0, 0}}, 10, Plane{{0, 1, 0}, 0}, h)); // on the plane, along it
    CHECK(!col::raycast(Ray3{{0, 1, 0}, {1, 0, 0}}, 10, Plane{{0, 1, 0}, 0}, h));
    CHECK(!col::raycast(Ray3{{-5, 2, 0}, {1, 0, 0}}, 10, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h)); // outside a slab
    CHECK(col::raycast(Ray3{{-5, 0.5f, 0}, {1, 0, 0}}, 10, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h)); // inside the y and z slabs
    CHECK(h.distance == 4.0f);
}

NNH_TEST(raycast3d_behind_misses) {
    col::Hit3 h;
    CHECK(!col::raycast(Ray3{{5, 0, 0}, {1, 0, 0}}, 10, Sphere{{0, 0, 0}, 1}, h));
    CHECK(!col::raycast(Ray3{{5, 0, 0}, {1, 0, 0}}, 10, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h));
    CHECK(!col::raycast(Ray3{{0, 5, 0}, {0, 1, 0}}, 10, Plane{{0, 1, 0}, 0}, h));
}

NNH_TEST(raycast3d_max_distance) {
    col::Hit3 h;
    const Sphere s{{0, 0, -10}, 1};
    CHECK(col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, 9, s, h)); // exactly at the maximum: counts
    CHECK(h.distance == 9.0f && h.fraction == 1.0f);
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, 8.999f, s, h));
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, -1, s, h));
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, std::numeric_limits<float>::quiet_NaN(), s, h));
    CHECK(col::raycast(Ray3{{0, 0, 0}, {0, 0, -2}}, 4.5f, s, h)); // distances in units of the direction's length
    CHECK(h.distance == 4.5f && h.point == (Vec3{0, 0, -9}));
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, 2, Aabb3{{-1, -1, -6}, {1, 1, -4}}, h));
    CHECK(!col::raycast(Ray3{{0, 5, 0}, {0, -1, 0}}, 4, Plane{{0, 1, 0}, 0}, h));
    CHECK(col::raycast(Ray3{{0, 5, 0}, {0, -1, 0}}, 5, Plane{{0, 1, 0}, 0}, h));
}

NNH_TEST(raycast3d_box_edge_and_corner) {
    col::Hit3 h;
    const Aabb3 b{{-1, -1, -1}, {1, 1, 1}};
    // Through a corner diagonally: ties of the entry go to x, then y, then z.
    CHECK(col::raycast(Ray3{{-3, -3, -3}, {1, 1, 1}}, 10, b, h));
    CHECK(h.distance == 2.0f && h.normal == (Vec3{-1, 0, 0}) && h.point == (Vec3{-1, -1, -1}));
    CHECK(col::raycast(Ray3{{0, -3, -3}, {0, 1, 1}}, 10, b, h));
    CHECK(h.normal == (Vec3{0, -1, 0}));
    // Entering through the far side of each axis.
    CHECK(col::raycast(Ray3{{0, 0, 5}, {0, 0, -1}}, 10, b, h));
    CHECK(h.distance == 4.0f && h.normal == (Vec3{0, 0, 1}) && h.point.z == 1.0f);
    // The face coordinate is written exactly.
    CHECK(col::raycast(Ray3{{-3.1f, 0.3f, 0.7f}, {0.9f, 0.1f, -0.2f}}, 10, b, h));
    CHECK(h.point.x == -1.0f);
}

NNH_TEST(raycast3d_zero_direction_misses) {
    col::Hit3 h;
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, 0}}, 10, Sphere{{0, 0, 0}, 1}, h)); // even from inside
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, 0}}, 10, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h));
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {0, 0, 0}}, 10, Plane{{0, 1, 0}, 0}, h));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!col::raycast(Ray3{{0, 0, 0}, {nan, 0, 0}}, 10, Sphere{{0, 0, 0}, 1}, h));
}

namespace {

std::uint32_t golden_table() {
    nnh::Checksum sum;
    std::uint32_t state = 7;
    auto next = [&state] {
        state = state * 1664525u + 1013904223u;
        return float(int(state >> 9) % 2001 - 1000) / 100.0f; // -10..10 in hundredths
    };
    const Sphere s{{0.5f, -0.25f, 1}, 3.25f};
    const Aabb3 b{{-2, -1.5f, -3}, {2.5f, 1, 2}};
    const Plane p{{0.6f, 0.8f, 0}, 1.5f};
    for (int i = 0; i < 300; ++i) {
        const Ray3 r{{next(), next(), next()}, {next(), next(), next()}};
        col::Hit3 h;
        const bool hs = col::raycast(r, 50, s, h);
        sum.add(hs).add(h.distance).add(h.point.x).add(h.point.y).add(h.point.z).add(h.normal.x);
        h = {};
        const bool hb = col::raycast(r, 50, b, h);
        sum.add(hb).add(h.distance).add(h.point.x).add(h.normal.y);
        h = {};
        const bool hp = col::raycast(r, 50, p, h);
        sum.add(hp).add(h.distance).add(h.point.z);
    }
    return sum.value();
}

} // namespace

NNH_TEST(raycast3d_golden_distances) {
    const std::uint32_t plain = golden_table();
    std::uint32_t flushed = 0;
    {
        const nnh::floats::FlushScope console;
        flushed = golden_table();
    }
    CHECK(plain == flushed);
    if (plain != 0x8D488E6Fu) std::printf("raycast3d golden %08X\n", static_cast<unsigned>(plain));
    CHECK(plain == 0x8D488E6Fu); // recorded on the PC; Linux and the console must match
}
