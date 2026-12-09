#pragma once
/// @file nnh/checksum.hpp
/// A checksum of game state (spec 037, decision D58): fold values in order into 32 bits and print them as the eight
/// hex digits a `.nnhs` script compares between a PC run and a console run. FNV-1a 32 over each value's little-endian
/// bytes: what the engine's examples print. No allocation, no global state. See docs/api/checksum.md and
/// docs/guides/determinism.md.
///
/// **Experimental in 1.x.**
///
/// @code
/// struct Ship { nnh::Vec2 position; float heading; int shields; bool alive; };
/// constexpr void nnh_checksum_feed(nnh::Checksum& c, const Ship& s) {   // next to Ship, in its namespace
///     c.add(s.position).add(s.heading).add(s.shields).add(s.alive);
/// }
/// nnh::Checksum sum;
/// sum.add(frame).add(ship).add(score);
/// NNH_LOG_INFO(game, "sum %s", nnh::hex8(sum.value()).text);            // sum 6056F862
/// @endcode

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "nnh/math.hpp"

namespace nnh {

/// A running FNV-1a 32 sum. 4 bytes; the order of `add` calls matters.
///
/// What `add` folds:
/// - `bool`, enums and integers **by value**, whatever the type's size: 4 bytes when the value fits in 32 bits (signed
///   types: in the `int32` range, sign-extended), else 8. So `bool`, `short`, `int`, `std::size_t` and `std::int64_t`
///   holding 5 give one sum, and `std::size_t` or `long` (4 bytes on the 3DS, 8 on a PC) give the same sum everywhere.
///   Plain `char` folds as `unsigned char` (it is signed on x86, unsigned on ARM).
/// - `float`: its 4 bits; `double`: its 8. `-0.0f` and `0.0f` are different inputs. **Every NaN folds as one value**
///   (`7FC00000`): a NaN's bits differ between the PC and the console.
/// - any other type: through `nnh_checksum_feed(Checksum&, const T&)`, found in the type's namespace, which feeds the
///   members one by one. A struct cannot be folded whole (its padding bytes are not defined): that does not compile.
class Checksum {
public:
    template <class T>
    constexpr Checksum& add(const T& value) {
        if constexpr (std::is_floating_point_v<T>) {
            add_float(value);
        } else if constexpr (std::is_enum_v<T>) {
            add(static_cast<std::underlying_type_t<T>>(value));
        } else if constexpr (std::is_same_v<T, char>) {
            word(static_cast<unsigned char>(value)); // signed on x86, unsigned on ARM: one sum for a byte
        } else if constexpr (std::is_integral_v<T>) {
            if constexpr (sizeof(T) <= 4) {
                word(static_cast<std::uint32_t>(value));
            } else if constexpr (std::is_signed_v<T>) {
                const auto wide = static_cast<std::int64_t>(value);
                if (wide >= -2147483647 - 1 && wide <= 2147483647) word(static_cast<std::uint32_t>(wide));
                else wide_word(static_cast<std::uint64_t>(wide));
            } else {
                const auto wide = static_cast<std::uint64_t>(value);
                if (wide <= 0xFFFFFFFFu) word(static_cast<std::uint32_t>(wide));
                else wide_word(wide);
            }
        } else if constexpr (requires(Checksum& c) { nnh_checksum_feed(c, value); }) {
            nnh_checksum_feed(*this, value);
        } else {
            static_assert(std::is_void_v<T>, // always false here
                          "nnh::Checksum: feed its members one by one: write nnh_checksum_feed(nnh::Checksum&, const "
                          "T&) in the type's namespace (a struct's padding bytes cannot be folded)");
        }
        return *this;
    }

    /// Folds `size` bytes as they are (a string, a packed buffer). Never a struct with padding.
    Checksum& add_bytes(const void* data, std::size_t size) {
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) sum_ = (sum_ ^ bytes[i]) * kPrime;
        return *this;
    }

    constexpr std::uint32_t value() const { return sum_; }

private:
    static constexpr std::uint32_t kPrime = 16777619u;

    constexpr void word(std::uint32_t w) {
        for (int i = 0; i < 4; ++i) sum_ = (sum_ ^ ((w >> (8 * i)) & 0xFFu)) * kPrime;
    }
    constexpr void wide_word(std::uint64_t w) {
        word(static_cast<std::uint32_t>(w));
        word(static_cast<std::uint32_t>(w >> 32u));
    }
    constexpr void add_float(float f) {
        word(f != f ? 0x7FC00000u : __builtin_bit_cast(std::uint32_t, f));
    }
    constexpr void add_float(double d) {
        wide_word(d != d ? 0x7FF8000000000000ull : __builtin_bit_cast(std::uint64_t, d));
    }
    constexpr void add_float(long double) = delete; // its size differs between systems: cast to double

    std::uint32_t sum_ = 0x811C9DC5u;
};

/// The feed of `Vec2`, and the pattern a game copies for its own structs (members in a fixed order).
constexpr void nnh_checksum_feed(Checksum& c, Vec2 v) { c.add(v.x).add(v.y); }

/// Eight upper-case hex digits and a terminating 0.
struct Hex8 {
    char text[9];
};

/// `value` as the eight upper-case hex digits the engine's examples print: `hex8(0x1A).text` is "0000001A".
constexpr Hex8 hex8(std::uint32_t value) {
    Hex8 out{};
    for (int i = 0; i < 8; ++i) out.text[i] = "0123456789ABCDEF"[(value >> (28 - 4 * i)) & 0xFu];
    return out;
}

} // namespace nnh
