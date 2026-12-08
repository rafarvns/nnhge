// Spec 040 FR-7, FR-12, FR-14 (T1.2): the submission order with groups — background first in call order, the world as
// spec 026 orders it, overlays last in call order — and, without groups, today's order bit for bit.

#include <cstdint>
#include <cstring>

#include "gfx3d/pass3d.hpp"
#include "test.hpp"

namespace {

/// Spec 026's order, as it was before spec 040 (the reference for FR-14).
int reference_order(const bool* visible, const bool* blended, const float* depth, int count, std::uint16_t* order) {
    int n = 0;
    for (int i = 0; i < count; ++i)
        if (visible[i]) order[n++] = static_cast<std::uint16_t>(i);
    const int opaque = n;
    for (int i = 0; i < count; ++i)
        if (visible[i] && blended[i]) order[n++] = static_cast<std::uint16_t>(i);
    for (int a = opaque + 1; a < n; ++a) { // stable insertion sort, farther first
        const std::uint16_t v = order[a];
        int b = a;
        while (b > opaque && depth[v] < depth[order[b - 1]]) {
            order[b] = order[b - 1];
            --b;
        }
        order[b] = v;
    }
    return n;
}

std::uint32_t g_seed = 12345;
std::uint32_t next() {
    g_seed = g_seed * 1664525u + 1013904223u;
    return g_seed >> 8;
}

} // namespace

NNH_TEST(order_without_groups_is_todays) {
    constexpr int kMax = 40;
    for (int round = 0; round < 300; ++round) {
        const int count = static_cast<int>(next() % kMax);
        bool visible[kMax], blended[kMax];
        float depth[kMax];
        std::uint8_t group[kMax] = {};
        for (int i = 0; i < count; ++i) {
            visible[i] = next() % 5 != 0;
            blended[i] = next() % 3 == 0;
            depth[i] = -static_cast<float>(next() % 8); // many ties
        }
        std::uint16_t want[2 * kMax], got[2 * kMax], scratch[kMax], got2[2 * kMax];
        const int n = reference_order(visible, blended, depth, count, want);
        const nnh::detail::Order o = nnh::detail::order_draws(visible, blended, depth, count, got, scratch);
        const nnh::detail::Order o2 = nnh::detail::order_draws(visible, blended, depth, count, got2, scratch, group);
        CHECK(o.background == 0 && o.overlay == 0 && o.opaque + o.blended == n);
        CHECK(o2.background == 0 && o2.overlay == 0 && o2.opaque == o.opaque && o2.blended == o.blended);
        CHECK(std::memcmp(want, got, sizeof(std::uint16_t) * static_cast<std::size_t>(n)) == 0);
        CHECK(std::memcmp(want, got2, sizeof(std::uint16_t) * static_cast<std::size_t>(n)) == 0);
    }
}

NNH_TEST(background_first_in_call_order) {
    const bool visible[5] = {true, true, true, true, true};
    const bool blended[5] = {false, true, false, false, true};
    const float depth[5] = {-1, -2, -3, -4, -5};
    const std::uint8_t group[5] = {0, 1, 0, 1, 0}; // 1 = background
    std::uint16_t order[10], scratch[5];
    const nnh::detail::Order o = nnh::detail::order_draws(visible, blended, depth, 5, order, scratch, group);
    CHECK(o.background == 2 && o.opaque == 3 && o.blended == 1 && o.overlay == 0);
    const std::uint16_t want[6] = {1, 3, 0, 2, 4, 4};
    CHECK(std::memcmp(order, want, sizeof want) == 0);
}

NNH_TEST(overlays_last_in_call_order_after_blended) {
    const bool visible[6] = {true, true, true, false, true, true};
    const bool blended[6] = {true, false, true, false, true, false};
    const float depth[6] = {-9, -1, -2, -3, -8, -20};
    const std::uint8_t group[6] = {2, 0, 0, 2, 2, 0}; // 2 = overlay; record 3 isn't visible
    std::uint16_t order[12], scratch[6];
    const nnh::detail::Order o = nnh::detail::order_draws(visible, blended, depth, 6, order, scratch, group);
    CHECK(o.background == 0 && o.opaque == 3 && o.blended == 1 && o.overlay == 2);
    const std::uint16_t want[6] = {1, 2, 5, 2, 0, 4}; // overlays 0 then 4 (call order, though 0 is farther)
    CHECK(std::memcmp(order, want, sizeof want) == 0);
}
