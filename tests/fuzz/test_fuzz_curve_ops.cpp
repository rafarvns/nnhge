// Mini-fuzz of curves and cursors (spec 042 T2.4): random bytes in both modes (bounded points must answer finite values)
// and hand-made extremes. The real fuzzing (libFuzzer + ASan, fuzz_curve_ops) runs on Linux.

#include <cstdint>
#include <cstring>
#include <limits>

#include "fuzz_curve_ops.hpp"
#include "test.hpp"

NNH_TEST(curve_ops_target_survives_random_inputs) {
    static std::uint8_t buffer[1024];
    std::uint32_t state = 42;
    for (int run = 0; run < 400; ++run) {
        state = state * 1664525u + 1013904223u;
        const std::size_t size = 2 + (state >> 8) % (sizeof buffer - 2);
        for (std::size_t i = 0; i < size; ++i) {
            state = state * 1664525u + 1013904223u;
            buffer[i] = static_cast<std::uint8_t>(state >> 24);
        }
        buffer[0] = static_cast<std::uint8_t>((buffer[0] & 0xC0) | (4 + run % 30)); // mostly valid counts
        buffer[1] = static_cast<std::uint8_t>(run % 3 == 0 ? buffer[1] : 8 + run % 57);
        CHECK(nnh::fuzz::curve_ops_target(buffer, size) == 0);
    }
}

NNH_TEST(curve_ops_target_survives_extremes) {
    const float specials[] = {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 3e38f,
                              -3e38f, 1e-40f, 0.0f, 1e7f};
    std::uint8_t in[2 + 12 * 5 + 5 * 8] = {};
    in[0] = 5; // five raw points
    in[1] = 32;
    for (float a : specials) {
        for (int i = 0; i < 15; ++i) {
            const float v = (i % 4 == 0) ? a : float(i * 7);
            std::memcpy(in + 2 + 4 * i, &v, 4);
        }
        for (int op = 0; op < 8; ++op) {
            in[62 + 5 * op] = static_cast<std::uint8_t>(op);
            std::memcpy(in + 63 + 5 * op, &a, 4);
        }
        CHECK(nnh::fuzz::curve_ops_target(in, sizeof in) == 0);
        in[0] = static_cast<std::uint8_t>(in[0] ^ 0x40); // closed and open
        CHECK(nnh::fuzz::curve_ops_target(in, sizeof in) == 0);
    }
}
