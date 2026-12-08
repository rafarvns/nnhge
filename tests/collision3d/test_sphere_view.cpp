// Queries over the game's spheres (spec 042 FR-11; T3.4, AC-6): 64 spheres with a layer mask, the nearest unmasked
// first, "all" sorted with ties by index, the total beyond the capacity, member-pointer views with the game's layer
// enum, `ignore`, and the spheres overlapping one.

#include "alloc_counter.hpp"
#include "nnh/collision3d.hpp"
#include "test.hpp"

using nnh::Ray3;
using nnh::Sphere;
using nnh::Vec3;
namespace col = nnh::collision;

namespace {

enum GameLayers : col::Layers { kWorld = col::kDefaultLayer, kEnemy = col::layer(1), kPickup = col::layer(2) };

struct Drone {
    int hp = 0;
    Sphere body{};
    GameLayers layers = kEnemy;
    float pad = 0;
};

// 64 spheres along −z at z = −2, −4, …, every fourth a pickup.
void make_line(Sphere* spheres, col::Layers* layers) {
    for (int i = 0; i < 64; ++i) {
        spheres[i] = Sphere{{0, 0, -2.0f * float(i + 1)}, 0.5f};
        layers[i] = i % 4 == 3 ? col::Layers{kPickup} : col::Layers{kEnemy};
    }
}

} // namespace

NNH_TEST(sphere_view_first_hit_is_nearest_unmasked) {
    Sphere spheres[64];
    col::Layers layers[64];
    make_line(spheres, layers);
    const col::SphereView v = col::sphere_view(spheres, layers, 64);
    const Ray3 ray{{0, 0, 0}, {0, 0, -1}};
    col::Hit3 h;
    nnh::test::alloc_counter::reset();
    nnh::test::alloc_counter::enable(true);
    CHECK(col::raycast(ray, 1000, v, h, {.mask = kPickup}));
    CHECK(h.index == 3 && h.distance == 7.5f);
    CHECK(col::raycast(ray, 1000, v, h));
    CHECK(h.index == 0);
    CHECK(!col::raycast(ray, 7, v, h, {.mask = kPickup}));
    CHECK(!col::raycast(ray, 1000, v, h, {.mask = kWorld}));
    nnh::test::alloc_counter::enable(false);
    CHECK(nnh::test::alloc_counter::count() == 0);
}

NNH_TEST(sphere_view_all_sorted_ties_by_index) {
    // Listed far to near, with a tie: the result is near to far, the tie by index.
    const Sphere spheres[] = {{{0, 0, -9}, 1}, {{0, 0, -3}, 1}, {{0, 0, -6}, 1}, {{0, 0, -3}, 1}};
    col::Hit3 hits[4];
    const int n = col::raycast_all(Ray3{{0, 0, 0}, {0, 0, -1}}, 100, col::sphere_view(spheres, 4), hits, 4);
    CHECK(n == 4);
    CHECK(hits[0].index == 1 && hits[1].index == 3 && hits[2].index == 2 && hits[3].index == 0);
    CHECK(hits[0].distance == 2.0f && hits[3].distance == 8.0f);
    const int m = col::segment_cast_all({0, 0, 0}, {0, 0, -10}, col::sphere_view(spheres, 4), hits, 4);
    CHECK(m == 4 && hits[0].fraction == 0.2f && hits[3].index == 0);
}

NNH_TEST(sphere_view_reports_the_total_beyond_capacity) {
    Sphere spheres[64];
    col::Layers layers[64];
    make_line(spheres, layers);
    col::Hit3 hits[5];
    const int n = col::raycast_all(Ray3{{0, 0, 0}, {0, 0, -1}}, 1000, col::sphere_view(spheres, layers, 64), hits, 5,
                                   {.mask = kEnemy});
    CHECK(n == 48);
    CHECK(hits[0].index == 0 && hits[1].index == 1 && hits[2].index == 2 && hits[3].index == 4 && hits[4].index == 5);
    CHECK(col::raycast_all(Ray3{{0, 0, 0}, {0, 0, -1}}, 1000, col::sphere_view(spheres, 64), nullptr, 0) == 64);
}

NNH_TEST(sphere_view_member_pointers_and_layer_enum) {
    Drone drones[3];
    drones[0].body = {{0, 0, -10}, 1};
    drones[1].body = {{0, 0, -5}, 1};
    drones[1].layers = kPickup;
    drones[2].body = {{0, 0, -7}, 1};
    const col::SphereView v = col::sphere_view(drones, 3, &Drone::body, &Drone::layers);
    col::Hit3 h;
    CHECK(col::segment_cast({0, 0, 0}, {0, 0, -20}, v, h, {.mask = kEnemy}));
    CHECK(h.index == 2 && h.fraction == 0.3f);
    CHECK(col::segment_cast({0, 0, 0}, {0, 0, -20}, col::sphere_view(drones, 3, &Drone::body), h));
    CHECK(h.index == 1);
    CHECK(col::sphere_cast(Sphere{{3, 0, 0}, 2.5f}, {3, 0, -20}, v, h)); // passes 3 from the axis: summed radius 3.5
    CHECK(!h.inside && h.index == 1);
    CHECK(!col::sphere_cast(Sphere{{3, 0, 0}, 1.5f}, {3, 0, -20}, v, h)); // summed radius 2.5: misses
}

NNH_TEST(sphere_view_ignore) {
    const Sphere spheres[] = {{{0, 0, 0}, 1}, {{0, 0, -5}, 1}};
    col::Hit3 h;
    // A shot from inside its own sphere: ignore it.
    CHECK(col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, 100, col::sphere_view(spheres, 2), h));
    CHECK(h.index == 0 && h.inside);
    CHECK(col::raycast(Ray3{{0, 0, 0}, {0, 0, -1}}, 100, col::sphere_view(spheres, 2), h, {.ignore = 0}));
    CHECK(h.index == 1 && h.distance == 4.0f);
}

NNH_TEST(spheres_overlapping_in_index_order) {
    Sphere spheres[64];
    col::Layers layers[64];
    make_line(spheres, layers);
    int found[4];
    const int n = col::spheres_overlapping(col::sphere_view(spheres, layers, 64), Sphere{{0, 0, -10}, 4.6f}, found, 4);
    CHECK(n == 5); // z = −6 … −14 touch a radius of 4.6 + 0.5
    CHECK(found[0] == 2 && found[1] == 3 && found[2] == 4 && found[3] == 5);
    CHECK(col::spheres_overlapping(col::sphere_view(spheres, layers, 64), Sphere{{0, 0, -10}, 4.6f}, found, 4,
                                   {.mask = kPickup}) == 1);
    CHECK(found[0] == 3);
    CHECK(col::spheres_overlapping(col::SphereView{}, Sphere{}, found, 4) == 0);
}
