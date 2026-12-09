// hash and hash_unit (spec 037 FR-2, FR-3; T1.3): goldens for one, two and three integers, the documented
// "missing integers are zero" rule, and the float's range.

#include "nnh/random.hpp"
#include "test.hpp"

static_assert(nnh::hash(1, 2) == nnh::hash(1, 2, 0, 0));
static_assert(nnh::hash(1, 2, 3) == nnh::hash(1, 2, 3, 0));

NNH_TEST(hash_goldens_one_two_three) {
    CHECK(nnh::hash(0, 0) == 0xA2A56991u);
    CHECK(nnh::hash(1, 17) == 0x49BDFA58u);
    CHECK(nnh::hash(1, 17, 2400) == 0x184B24E2u);
    CHECK(nnh::hash(1, 17, 2400, 3) == 0x22D5EA40u);
    CHECK(nnh::hash(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu) == 0x3695520Au);
    CHECK(nnh::hash_unit(1, 17) == 0.28805506229400635f);
}

NNH_TEST(hash_missing_integers_are_zero) {
    for (std::uint32_t i = 0; i < 100; ++i) {
        CHECK(nnh::hash(i, i * 3) == nnh::hash(i, i * 3, 0));
        CHECK(nnh::hash(i, i * 3, 0) == nnh::hash(i, i * 3, 0, 0));
    }
}

NNH_TEST(hash_each_input_matters) {
    const std::uint32_t base = nnh::hash(5, 6, 7, 8);
    CHECK(nnh::hash(4, 6, 7, 8) != base);
    CHECK(nnh::hash(5, 7, 7, 8) != base);
    CHECK(nnh::hash(5, 6, 8, 8) != base);
    CHECK(nnh::hash(5, 6, 7, 9) != base);
    CHECK(nnh::hash(5, 7, 6, 8) != base); // the order too
}

NNH_TEST(hash_unit_in_range) {
    float smallest = 1, largest = 0;
    for (std::uint32_t i = 0; i < 100000; ++i) {
        const float u = nnh::hash_unit(42, i, i >> 3);
        CHECK(u >= 0.0f && u < 1.0f);
        smallest = u < smallest ? u : smallest;
        largest = u > largest ? u : largest;
    }
    CHECK(smallest < 0.001f);
    CHECK(largest > 0.999f);
}
