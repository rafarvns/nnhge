// The sound-facts fuzz target's mini-fuzz (spec 035 AC-7): every fixture, whole and mutated (bytes flipped, cut).
// libFuzzer runs the same target on the build VM (tests/fuzz/libfuzzer_sound_facts.cpp).

#include <cstdio>
#include <cstring>

#include "fuzz_targets.hpp"
#include "test.hpp"

namespace {

std::uint32_t next(std::uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return s >> 8;
}

} // namespace

NNH_TEST(sound_facts_target_survives_mutated_inputs) {
    static std::uint8_t file[24 * 1024];
    static std::uint8_t buffer[sizeof file];
    const char* fixtures[] = {"sounds/ok_mono16.wav", "sounds/sweep_stereo_32k_loop.ogg", "sounds/sweep_mono_22k.ogg",
                              "audio/big_list.wav", "audio/truncated.ogg", "audio/bad_crc_last.ogg"};
    std::uint32_t state = 4242;
    for (const char* name : fixtures) {
        char path[512];
        std::snprintf(path, sizeof path, "%s/%s", NNH_TEST_DATA_DIR, name);
        std::FILE* f = std::fopen(path, "rb");
        CHECK(f != nullptr);
        if (f == nullptr) continue;
        const std::size_t size = std::fread(file, 1, sizeof file, f);
        std::fclose(f);
        CHECK(size > 0 && size < sizeof file);
        nnh::fuzz::sound_facts_target(file, size);
        for (int i = 0; i < 400; ++i) {
            std::memcpy(buffer, file, size);
            const std::size_t n = i % 4 == 0 ? next(state) % size : size;
            const int flips = 1 + static_cast<int>(next(state) % 4);
            for (int k = 0; k < flips; ++k) {
                // Mostly the headers (the first 64 bytes and the last 300), where the reader looks.
                const std::size_t at = k % 2 == 0 ? next(state) % 64 : size - 1 - next(state) % (size < 300 ? size : 300);
                buffer[at % size] ^= static_cast<std::uint8_t>(1 + next(state) % 255);
            }
            nnh::fuzz::sound_facts_target(buffer, n);
        }
    }
    nnh::fuzz::sound_facts_target(nullptr, 0);
}
