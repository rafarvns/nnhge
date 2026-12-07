// Random (spec 037 FR-1, FR-3; T1.1, T1.2): PCG32 against its published reference values, goldens of fixed seeds,
// the helpers' bounds over 100,000 draws, copies, and compile-time evaluation agreeing with run time.

#include "nnh/random.hpp"
#include "test.hpp"

#include <type_traits>

using nnh::Random;

static_assert(sizeof(Random) == 16);
static_assert(std::is_trivially_copyable_v<Random>);

namespace {

constexpr std::uint32_t nth(std::uint64_t seed, std::uint64_t stream, int n) {
    Random r{seed, stream};
    std::uint32_t v = 0;
    for (int i = 0; i <= n; ++i) v = r.next();
    return v;
}

// The compiler's evaluation: the published pcg32 demo output for seed 42, stream 54.
static_assert(nth(42, 54, 0) == 0xA15C02B7u);
static_assert(nth(42, 54, 5) == 0xCBED606Eu);

constexpr float third_unit(std::uint64_t seed) {
    Random r{seed};
    (void)r.unit();
    (void)r.unit();
    return r.unit();
}

} // namespace

NNH_TEST(random_matches_the_reference) {
    // pcg32_srandom_r(&rng, 42u, 54u) of the reference implementation (pcg-c-basic's demo, "Round 1").
    const std::uint32_t expected[6] = {0xA15C02B7u, 0x7B47F409u, 0xBA1D3330u, 0x83D2F293u, 0xBFA4784Bu, 0xCBED606Eu};
    Random r{42, 54};
    for (const std::uint32_t e : expected) CHECK(r.next() == e);
}

NNH_TEST(random_golden_seeds) {
    Random zero; // seed 0, stream 0
    const std::uint32_t first = zero.next();
    const std::uint32_t second = zero.next();
    CHECK(first == nth(0, 0, 0));
    CHECK(second == nth(0, 0, 1));
    CHECK(first == 0xE4C14788u);
    CHECK(second == 0x379C6516u);
    Random a{1234};
    CHECK(a.next() == 0x5AE792FAu);
    CHECK(a.range(1, 6) == 6);
    CHECK(a.unit() == 0.95642465353012085f);
    CHECK(a.range(-2.0f, 2.0f) == 1.7901639938354492f);
    CHECK(a.below(1000) == 636u);
    Random r{1234};
    (void)r.unit();
    (void)r.unit();
    CHECK(r.unit() == third_unit(1234)); // run time = compile time
    // Different streams of one seed part at once.
    CHECK(Random(7, 0).next() != Random(7, 1).next());
}

NNH_TEST(random_copy_continues) {
    Random a{99, 3};
    for (int i = 0; i < 10; ++i) (void)a.next();
    Random b = a;
    Random c{0};
    c.state = a.state; // what a save file keeps
    c.inc = a.inc;
    for (int i = 0; i < 100; ++i) {
        const std::uint32_t v = a.next();
        CHECK(b.next() == v);
        CHECK(c.next() == v);
    }
}

NNH_TEST(random_below_is_unbiased_at_the_bounds) {
    Random r{5};
    bool low = false, high = false;
    int counts[6] = {};
    for (int i = 0; i < 100000; ++i) {
        const std::uint32_t v = r.below(6);
        CHECK(v < 6u);
        if (v < 6u) ++counts[v];
        low = low || v == 0;
        high = high || v == 5;
    }
    CHECK(low);
    CHECK(high);
    for (const int n : counts) CHECK(n > 16000 && n < 17400); // 16,667 each; far outside: a biased method
    CHECK(r.below(1) == 0u);
    CHECK(r.below(0) == 0u);
    // A bound just above 2³¹ makes the rejection loop run often: still inside.
    for (int i = 0; i < 1000; ++i) CHECK(r.below(0x80000001u) < 0x80000001u);
}

NNH_TEST(random_range_int_is_closed) {
    Random r{6};
    bool lo = false, hi = false;
    for (int i = 0; i < 100000; ++i) {
        const std::int32_t v = r.range(-3, 3);
        CHECK(v >= -3 && v <= 3);
        lo = lo || v == -3;
        hi = hi || v == 3;
    }
    CHECK(lo);
    CHECK(hi);
    CHECK(r.range(7, 7) == 7);
    const Random before = r;
    CHECK(r.range(5, 2) == 5); // an empty range: lo, and nothing drawn
    CHECK(r.state == before.state);
    const std::int32_t whole = r.range(INT32_MIN, INT32_MAX); // the full range: any value
    (void)whole;
    CHECK(r.state != before.state);
}

NNH_TEST(random_unit_is_below_one) {
    Random r{7};
    float smallest = 1, largest = 0;
    for (int i = 0; i < 100000; ++i) {
        const float u = r.unit();
        CHECK(u >= 0.0f && u < 1.0f);
        smallest = u < smallest ? u : smallest;
        largest = u > largest ? u : largest;
    }
    CHECK(smallest < 0.001f);
    CHECK(largest > 0.999f);
}

NNH_TEST(random_range_float_is_half_open) {
    Random r{8};
    for (int i = 0; i < 100000; ++i) {
        const float v = r.range(10.0f, 10.000001f); // two neighbouring floats: rounding wants to reach hi
        CHECK(v >= 10.0f && v < 10.000001f);
        const float w = r.range(-5.0f, 5.0f);
        CHECK(w >= -5.0f && w < 5.0f);
    }
    CHECK(r.range(3.0f, 3.0f) == 3.0f);
}

NNH_TEST(random_chance_0_and_1) {
    Random r{9};
    int hits = 0;
    for (int i = 0; i < 100000; ++i) {
        CHECK(!r.chance(0.0f));
        CHECK(r.chance(1.0f));
        if (r.chance(0.25f)) ++hits;
    }
    CHECK(hits > 24000 && hits < 26000);
}

NNH_TEST(random_sign_is_plus_or_minus_one) {
    Random r{10};
    int plus = 0;
    for (int i = 0; i < 10000; ++i) {
        const float s = r.sign();
        CHECK(s == 1.0f || s == -1.0f);
        if (s > 0) ++plus;
    }
    CHECK(plus > 4700 && plus < 5300);
}
