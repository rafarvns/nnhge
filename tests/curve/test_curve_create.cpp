// Making a curve (spec 042 FR-1, FR-5; T1.1, AC-3): refusals name the point, nothing is half-built, create_in allocates
// nothing and answers the same bits as create, bytes_for matches the block.

#include <cstring>
#include <limits>

#include "alloc_counter.hpp"
#include "curve_fixtures.hpp"
#include "nnh/memory.hpp"
#include "test.hpp"

using curve_test::kUneven;
using curve_test::kUnevenCount;

namespace {
bool says(const nnh::Result<nnh::Curve3>& r, const char* text) {
    return !r && r.error().code == nnh::ErrorCode::InvalidArgument && std::strstr(r.error().message, text) != nullptr;
}
} // namespace

NNH_TEST(curve_refuses_three_points) {
    const int before = nnh::mem::live_allocations();
    const nnh::Result<nnh::Curve3> r = nnh::Curve3::create({.points = kUneven, .count = 3});
    CHECK(says(r, "needs 4 points or more, got 3"));
    CHECK(nnh::mem::live_allocations() == before);
    CHECK(says(nnh::Curve3::create({.points = kUneven, .count = 1025}), "1024 points at most"));
    CHECK(says(nnh::Curve3::create({.points = nullptr, .count = 4}), "no points"));
    CHECK(says(nnh::Curve3::create({.points = kUneven, .count = 4, .samples_per_segment = 7}), "outside 8..64"));
    CHECK(says(nnh::Curve3::create({.points = kUneven, .count = 4, .samples_per_segment = 65}), "outside 8..64"));
    CHECK(says(nnh::Curve3::create({.points = kUneven, .count = 4, .up = {0, 0, 0}}), "up is zero"));
}

NNH_TEST(curve_names_the_repeated_point) {
    nnh::Vec3 p[5] = {{0, 0, 0}, {0, 0, -10}, {5, 0, -20}, {5, 0, -20.0001f}, {9, 0, -30}};
    const int before = nnh::mem::live_allocations();
    CHECK(says(nnh::Curve3::create({.points = p, .count = 5}), "point 3 repeats point 2"));
    CHECK(nnh::mem::live_allocations() == before);
    // Closed: the last point repeating the first.
    nnh::Vec3 q[4] = {{0, 0, 0}, {10, 0, 0}, {10, 0, -10}, {0, 0, 0.0002f}};
    CHECK(nnh::Curve3::create({.points = q, .count = 4}).ok());
    CHECK(says(nnh::Curve3::create({.points = q, .count = 4, .closed = true}), "point 0 repeats point 3"));
}

NNH_TEST(curve_names_the_nan_point) {
    nnh::Vec3 p[5] = {{0, 0, 0}, {0, 0, -10}, {5, 0, -20}, {7, 0, -25}, {9, 0, -30}};
    p[2].y = std::numeric_limits<float>::quiet_NaN();
    CHECK(says(nnh::Curve3::create({.points = p, .count = 5}), "point 2 is not finite"));
    p[2].y = 0;
    p[4].z = std::numeric_limits<float>::infinity();
    CHECK(says(nnh::Curve3::create({.points = p, .count = 5}), "point 4 is not finite"));
}

NNH_TEST(curve_bytes_for_matches_the_block) {
    const nnh::CurveDesc d{.points = kUneven, .count = kUnevenCount};
    // 32-byte header + 12 per point + 4 per knot interval (segments + 2) + 4 per sample (segments × 32 + 1).
    CHECK(nnh::Curve3::bytes_for(d) == 32u + 12u * 6u + 4u * 7u + 4u * (5u * 32u + 1u));
    const nnh::CurveDesc closed{.points = kUneven, .count = kUnevenCount, .closed = true, .samples_per_segment = 8};
    CHECK(nnh::Curve3::bytes_for(closed) == 32u + 12u * 6u + 4u * 8u + 4u * (6u * 8u + 1u));
    CHECK(nnh::Curve3::bytes_for({.points = kUneven, .count = 3}) == 0u);
    const nnh::MemStats heap0 = nnh::mem::region_stats(nnh::MemRegion::Heap);
    {
        nnh::Result<nnh::Curve3> c = nnh::Curve3::create(d);
        CHECK(c.ok());
        CHECK(nnh::mem::region_stats(nnh::MemRegion::Heap).bytes - heap0.bytes == nnh::Curve3::bytes_for(d));
    }
    CHECK(nnh::mem::region_stats(nnh::MemRegion::Heap).bytes == heap0.bytes);
}

NNH_TEST(curve_create_in_allocates_nothing) {
    const nnh::CurveDesc d{.points = kUneven, .count = kUnevenCount};
    alignas(4) static unsigned char storage[4096];
    CHECK(nnh::Curve3::bytes_for(d) <= sizeof storage);
    nnh::Curve3 made = curve_test::make(kUneven, kUnevenCount);
    const int live = nnh::mem::live_allocations();
    nnh::test::alloc_counter::reset();
    nnh::test::alloc_counter::enable(true);
    {
        nnh::Result<nnh::Curve3> r = nnh::Curve3::create_in(d, storage, sizeof storage);
        CHECK(r.ok());
        const nnh::Curve3& c = r.value();
        CHECK(curve_test::same_bits(c.length(), made.length()));
        for (int i = 0; i <= 100; ++i) {
            const float s = made.length() * float(i) / 100.0f;
            CHECK(curve_test::same_bits(c.position_at(s), made.position_at(s)));
            CHECK(curve_test::same_bits(c.frame_at(s).up, made.frame_at(s).up));
        }
    }
    nnh::test::alloc_counter::enable(false);
    CHECK(nnh::test::alloc_counter::count() == 0);
    CHECK(nnh::mem::live_allocations() == live);
    // Too small or misaligned storage is refused.
    CHECK(says(nnh::Curve3::create_in(d, storage, 64), "64 bytes"));
    CHECK(says(nnh::Curve3::create_in(d, storage + 1, sizeof storage - 1), "aligned"));
}

NNH_TEST(curve_moves_and_reports_its_counts) {
    nnh::Curve3 a = curve_test::make(kUneven, kUnevenCount);
    CHECK(a.valid() && !a.closed() && a.point_count() == 6 && a.segment_count() == 5 && a.samples_per_segment() == 32);
    nnh::Curve3 b = std::move(a);
    CHECK(!a.valid() && b.valid());
    CHECK(a.length() == 0.0f && a.position_at(3.0f) == nnh::Vec3{});
    nnh::Curve3 loop = curve_test::make(curve_test::kLoop, curve_test::kLoopCount, true);
    CHECK(loop.closed() && loop.segment_count() == 5);
    CHECK(loop.point_distance(5) == loop.length());
    b = std::move(loop);
    CHECK(b.closed() && !loop.valid());
}
