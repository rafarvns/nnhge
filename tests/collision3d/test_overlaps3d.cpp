// Overlaps of 3D shapes (spec 042 FR-8; T3.1): every pair, exact touching overlaps, contains on the boundary, and
// the shapes still reachable through <nnh/mesh.hpp> (moved there from it).

#include "nnh/collision3d.hpp"
#include "nnh/mesh.hpp"
#include "test.hpp"

using nnh::Aabb3;
using nnh::Sphere;
using nnh::Vec3;
namespace col = nnh::collision;

NNH_TEST(overlaps3d_every_pair) {
    const Sphere a{{0, 0, 0}, 1}, b{{1.5f, 0, 0}, 1}, far{{5, 0, 0}, 1};
    CHECK(col::overlaps(a, b) && col::overlaps(b, a));
    CHECK(!col::overlaps(a, far));
    const Aabb3 box{{2, -1, -1}, {4, 1, 1}};
    CHECK(col::overlaps(b, box));
    CHECK(!col::overlaps(a, box));
    CHECK(col::overlaps(Sphere{{3, 0, 0}, 0.1f}, box)); // a sphere inside the box
    CHECK(!col::overlaps(Sphere{{5, 2, 2}, 1.7f}, box)); // past the corner: √3 = 1.732 away
    CHECK(col::overlaps(Sphere{{5, 2, 2}, 1.75f}, box));
    const Aabb3 other{{3, 0, 0}, {6, 2, 2}}, apart{{4.5f, 0, 0}, {6, 1, 1}};
    CHECK(col::overlaps(box, other) && col::overlaps(other, box));
    CHECK(!col::overlaps(box, apart));
    CHECK(!col::overlaps(box, Aabb3{{2, -1, 1.5f}, {4, 1, 2}})); // apart on z only
}

NNH_TEST(overlaps3d_touching_overlaps) {
    CHECK(col::overlaps(Sphere{{0, 0, 0}, 1}, Sphere{{2, 0, 0}, 1}));        // exactly touching
    CHECK(!col::overlaps(Sphere{{0, 0, 0}, 1}, Sphere{{2.0001f, 0, 0}, 1}));
    CHECK(col::overlaps(Sphere{{0, 0, 0}, 2}, Aabb3{{2, -1, -1}, {3, 1, 1}})); // the sphere touches a face
    CHECK(col::overlaps(Aabb3{{0, 0, 0}, {1, 1, 1}}, Aabb3{{1, 1, 1}, {2, 2, 2}})); // corner to corner
    CHECK(col::overlaps(Sphere{{0, 0, 0}, 0}, Sphere{{0, 0, 0}, 0}));          // two points at one place
}

NNH_TEST(contains_on_the_boundary) {
    const Sphere s{{1, 2, 3}, 2};
    CHECK(col::contains(s, {3, 2, 3}) && col::contains(s, {1, 2, 1}) && col::contains(s, {1, 2, 3}));
    CHECK(!col::contains(s, {3.001f, 2, 3}));
    const Aabb3 b{{-1, -2, -3}, {1, 2, 3}};
    CHECK(col::contains(b, {1, 2, 3}) && col::contains(b, {-1, -2, -3}) && col::contains(b, {0, 0, 0}));
    CHECK(!col::contains(b, {1.0001f, 0, 0}) && !col::contains(b, {0, 0, -3.001f}));
    // The mesh header still names the shapes (they moved to collision3d.hpp, which it includes).
    const nnh::Sphere from_mesh = nnh::Sphere{{0, 0, 0}, 1};
    CHECK(from_mesh.radius == 1.0f);
}
