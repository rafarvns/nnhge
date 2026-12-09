// Segments and moving spheres (spec 042 FR-9, FR-10; T3.3, AC-5): no tunnelling, a zero-length segment is a point
// test, the fraction of the move, a shot with a radius, and the first game's seven cases as one table.

#include <cmath>

#include "nnh/collision3d.hpp"
#include "test.hpp"

using nnh::Aabb3;
using nnh::Ray3;
using nnh::Sphere;
using nnh::Vec3;
namespace col = nnh::collision;

NNH_TEST(segment_cast_does_not_tunnel) {
    // A shot moving 50 units in one frame through a 1-unit target: the points before and after are both outside.
    const Sphere target{{0, 0, -20}, 0.5f};
    CHECK(!col::contains(target, {0, 0, 5}) && !col::contains(target, {0, 0, -45}));
    col::Hit3 h;
    CHECK(col::segment_cast({0, 0, 5}, {0, 0, -45}, target, h));
    CHECK(h.fraction == 0.49f && std::fabs(h.distance - 24.5f) < 1e-5f && std::fabs(h.point.z + 19.5f) < 1e-5f);
    CHECK(h.normal == (Vec3{0, 0, 1}));
    CHECK(col::segment_cast({0, 0, 5}, {0, 0, -45}, Aabb3{{-1, -1, -21}, {1, 1, -20}}, h));
    CHECK(h.fraction == 0.5f && h.normal == (Vec3{0, 0, 1}));
    CHECK(!col::segment_cast({0, 0, 5}, {0, 0, -10}, target, h)); // stops short
}

NNH_TEST(segment_cast_zero_length_is_a_point_test) {
    col::Hit3 h;
    CHECK(col::segment_cast({0, 0, 0.5f}, {0, 0, 0.5f}, Sphere{{0, 0, 0}, 1}, h));
    CHECK(h.inside && h.fraction == 0.0f && h.distance == 0.0f);
    CHECK(!col::segment_cast({0, 0, 3}, {0, 0, 3}, Sphere{{0, 0, 0}, 1}, h));
    CHECK(col::segment_cast({1, 1, 1}, {1, 1, 1}, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h));
    CHECK(!col::segment_cast({2, 1, 1}, {2, 1, 1}, Aabb3{{-1, -1, -1}, {1, 1, 1}}, h));
}

NNH_TEST(segment_cast_fraction) {
    col::Hit3 h;
    CHECK(col::segment_cast({-4, 0, 0}, {4, 0, 0}, Sphere{{0, 0, 0}, 2}, h));
    CHECK(h.fraction == 0.25f && h.distance == 2.0f && h.normal == (Vec3{-1, 0, 0}));
    CHECK(col::segment_cast({-4, 0, 0}, {-2, 0, 0}, Sphere{{0, 0, 0}, 2}, h)); // ends on the surface: counts
    CHECK(h.fraction == 1.0f);
}

NNH_TEST(sphere_cast_shot_with_a_radius) {
    col::Hit3 h;
    // A ball of radius 1 passing 1.5 from a target of radius 1: it touches (the summed radius is 2).
    CHECK(col::sphere_cast(Sphere{{-10, 1.5f, 0}, 1}, {10, 1.5f, 0}, Sphere{{0, 0, 0}, 1}, h));
    CHECK(h.fraction > 0.4f && h.fraction < 0.5f && !h.inside);
    CHECK(std::fabs(nnh::length(h.point - Vec3{0, 0, 0}) - 2.0f) < 1e-5f); // the moving centre at contact
    CHECK(std::fabs(nnh::length(h.normal) - 1.0f) < 1e-6f);
    CHECK(!col::sphere_cast(Sphere{{-10, 2.5f, 0}, 1}, {10, 2.5f, 0}, Sphere{{0, 0, 0}, 1}, h));
    CHECK(col::sphere_cast(Sphere{{0.5f, 0, 0}, 1}, {10, 0, 0}, Sphere{{0, 0, 0}, 1}, h)); // already overlapping
    CHECK(h.inside && h.normal == Vec3{});
}

NNH_TEST(the_first_games_seven_cases) {
    const Sphere s{{0, 0, -10}, 1};
    struct Case {
        const char* name;
        Vec3 from, to;
        bool hits;
        float fraction;
    };
    const Case cases[] = {
        {"tangent", {1, 0, 0}, {1, 0, -20}, true, 0.5f},
        {"inside", {0, 0, -10.5f}, {0, 0, -30}, true, 0.0f},
        {"parallel", {2, 0, 0}, {2, 0, -20}, false, 0},
        {"behind", {0, 0, -12}, {0, 0, -30}, false, 0},
        {"maximum distance", {0, 0, 0}, {0, 0, -8.5f}, false, 0},
        {"would tunnel", {0, 0, -8}, {0, 0, -60}, true, 1.0f / 52.0f},
        {"zero length", {0, 0.5f, -10}, {0, 0.5f, -10}, true, 0.0f},
    };
    for (const Case& c : cases) {
        col::Hit3 h;
        const bool hit = col::segment_cast(c.from, c.to, s, h);
        if (hit != c.hits) std::printf("case %s\n", c.name);
        CHECK(hit == c.hits);
        if (hit && c.hits) CHECK(std::fabs(h.fraction - c.fraction) < 1e-6f);
    }
}
