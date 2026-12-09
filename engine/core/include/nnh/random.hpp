#pragma once
/// @file nnh/random.hpp
/// Seeded random numbers for game logic (spec 037, decision D58): `Random`, a 16-byte generator value (PCG32), and
/// `hash`, a stateless function of a seed and up to three integers. Integers only inside, so a seed gives the same
/// numbers on the PC and the 3DS, with every compiler and optimisation level. No global state, no allocation, no libm.
/// The engine's own streams (particles, camera shake) are separate: nothing drawn here changes them.
/// See docs/api/random.md and docs/guides/determinism.md.
///
/// **Experimental in 1.x**: the sequences may still change; they are frozen by the changelog entry that declares this
/// header stable.
///
/// @code
/// nnh::Random rng{1234};                           // the same seed, the same game
/// const int drop = rng.range(1, 6);                // 1..6, each as likely
/// const float angle = rng.range(0.0f, nnh::kFullTurn);
/// if (rng.chance(0.25f)) spawn_bonus();
/// const float twinkle = nnh::hash_unit(seed, star, frame / 30);   // no generator per star
/// @endcode

#include <cstdint>

namespace nnh {

static_assert(sizeof(int) == 4, "nnh::Random::range(int, int) assumes a 32-bit int");

/// A PCG32 generator (XSH-RR 64/32, M. E. O'Neill's `pcg32`): 2⁶⁴ numbers per stream, 2⁶³ streams. Trivially copyable:
/// a copy continues the same sequence, so a game saves and restores `state` and `inc`. Every member is `constexpr`.
struct Random {
    /// The reference seeding: generators with the same `seed` and `stream` give the same numbers.
    constexpr explicit Random(std::uint64_t seed = 0, std::uint64_t stream = 0) : state(0), inc((stream << 1u) | 1u) {
        (void)next();
        state += seed;
        (void)next();
    }

    /// The next 32 bits.
    constexpr std::uint32_t next() {
        const std::uint64_t old = state;
        state = old * 6364136223846793005ull + inc;
        const auto xorshifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
        const auto rot = static_cast<std::uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((0u - rot) & 31u));
    }

    /// A whole number in [0, n), each as likely (no modulo bias): an index to pick from `n` things. `n` 0 answers 0.
    /// Usually one draw; now and then more (how many is part of the sequence, so it is the same everywhere).
    constexpr std::uint32_t below(std::uint32_t n) {
        if (n == 0) return 0;
        std::uint64_t m = static_cast<std::uint64_t>(next()) * n;
        if (static_cast<std::uint32_t>(m) < n) {
            const std::uint32_t reject = (0u - n) % n;
            while (static_cast<std::uint32_t>(m) < reject) m = static_cast<std::uint64_t>(next()) * n;
        }
        return static_cast<std::uint32_t>(m >> 32u);
    }

    /// A whole number in the closed range [lo, hi], each as likely. `hi < lo` answers `lo` (nothing is drawn).
    /// (Plain `int`, 32 bits on every system the engine targets: `std::int32_t` is `long` on the 3DS, and a call with
    /// two `int` literals must pick this form, not the float one.)
    constexpr int range(int lo, int hi) {
        if (hi < lo) return lo;
        const std::uint32_t span = static_cast<std::uint32_t>(hi) - static_cast<std::uint32_t>(lo) + 1u;
        const std::uint32_t offset = span == 0 ? next() : below(span); // span 0: the whole 32-bit range
        return static_cast<int>(static_cast<std::uint32_t>(lo) + offset);
    }

    /// A float in [0, 1): the top 24 bits × 2⁻²⁴, exact (never 1, a multiple of 2⁻²⁴).
    constexpr float unit() { return static_cast<float>(next() >> 8u) * (1.0f / 16777216.0f); }

    /// A float in [lo, hi) (`lo` when `hi <= lo`). One draw.
    constexpr float range(float lo, float hi) {
        const float value = lo + (hi - lo) * unit();
        return value < hi ? value : lo; // rounding may reach hi once in 2²⁴: answer lo instead
    }

    /// True with probability `p` (0 or less: never; 1 or more: always). One draw.
    constexpr bool chance(float p) { return unit() < p; }

    /// −1.0f or +1.0f, each as likely. One draw.
    constexpr float sign() { return (next() >> 31u) != 0 ? 1.0f : -1.0f; }

    std::uint64_t state; ///< public on purpose: save and restore both to continue a sequence
    std::uint64_t inc;   ///< the stream (always odd)
};

namespace detail {

/// The integer finalizer the engine uses inside (a lowbias32-style mix), written again here: the engine's private
/// streams do not include this header and are not changed by it (spec 037 FR-4).
constexpr std::uint32_t hash_mix(std::uint32_t x) {
    x ^= x >> 16u;
    x *= 0x7FEB352Du;
    x ^= x >> 15u;
    x *= 0x846CA68Bu;
    x ^= x >> 16u;
    return x;
}

} // namespace detail

/// A 32-bit number from a seed and up to three integers ("star 17 on frame 2400"): the same inputs, the same number,
/// with nothing kept between calls. `hash(s, a)` is `hash(s, a, 0, 0)`.
constexpr std::uint32_t hash(std::uint32_t seed, std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0) {
    constexpr std::uint32_t gamma = 0x9E3779B9u;
    std::uint32_t h = detail::hash_mix(seed + gamma);
    h = detail::hash_mix(h ^ a);
    h = detail::hash_mix((h + gamma) ^ b);
    h = detail::hash_mix((h + gamma) ^ c);
    return h;
}

/// The same as a float in [0, 1) (the top 24 bits × 2⁻²⁴).
constexpr float hash_unit(std::uint32_t seed, std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0) {
    return static_cast<float>(hash(seed, a, b, c) >> 8u) * (1.0f / 16777216.0f);
}

} // namespace nnh
