// Mini-fuzz of the read-ahead ring (D75): 2000 random byte strings of up to 2 KiB run as a file, a ring and a stream of
// reads, seeks and fills (fuzz_read_ahead.cpp aborts when a served read differs from reading the file). This is the
// property test the ring's byte-exactness rests on; the real fuzzing (libFuzzer + ASan, fuzz_read_ahead) runs on Linux.

#include <cstdint>

#include "fuzz_read_ahead.hpp"
#include "test.hpp"

NNH_TEST(read_ahead_target_survives_random_inputs) {
    static std::uint8_t buffer[2048];
    std::uint32_t state = 7509;
    for (int run = 0; run < 2000; ++run) {
        state = state * 1664525u + 1013904223u;
        const std::size_t size = (state >> 8) % sizeof buffer;
        for (std::size_t i = 0; i < size; ++i) {
            state = state * 1664525u + 1013904223u;
            buffer[i] = static_cast<std::uint8_t>(state >> 24);
        }
        CHECK(nnh::fuzz::read_ahead_target(buffer, size) == 0);
    }
}
