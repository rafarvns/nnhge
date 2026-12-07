// Checksum (spec 037 FR-7, FR-8; T2.1–T2.3): FNV-1a 32 over little-endian bytes, the fold rules for integers, floats
// and NaNs, the feed rule for a game's structs, bytes, and the eight-digit print.

#include "nnh/checksum.hpp"
#include "test.hpp"

#include <cstring>
#include <limits>

using nnh::Checksum;

namespace game {

struct Ship { // padded on every system: one byte, then a float
    bool alive = true;
    nnh::Vec2 position{3.5f, -2.0f};
    std::int16_t shields = 7;
};

constexpr void nnh_checksum_feed(Checksum& c, const Ship& s) {
    c.add(s.alive).add(s.position).add(s.shields);
}

enum class Mode : std::uint8_t { Title, Play = 5 };
enum class Wide : std::int64_t { Minus7 = -7 };

} // namespace game

namespace {

/// FNV-1a 32 written out here, byte by byte: what every example's private sum is.
std::uint32_t fnv(const unsigned char* bytes, std::size_t n, std::uint32_t h = 0x811C9DC5u) {
    for (std::size_t i = 0; i < n; ++i) h = (h ^ bytes[i]) * 16777619u;
    return h;
}

constexpr std::uint32_t folded_at_compile_time() {
    Checksum c;
    c.add(1).add(2.5f).add(true).add(nnh::Vec2{1, 2});
    return c.value();
}
static_assert(Checksum{}.value() == 0x811C9DC5u);
static_assert(sizeof(Checksum) == 4);

float nan_with(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

} // namespace

NNH_TEST(checksum_golden_list) {
    Checksum c;
    c.add(1).add(-2).add(std::uint32_t{0xDEADBEEFu}).add(2.5f).add(true).add(std::int64_t{-3}).add(0.1);
    c.add(std::uint64_t{0x123456789ull});
    // The same bytes through the plain FNV loop: 01 00 00 00 | FE FF FF FF | EF BE AD DE | 00 00 20 40 | 01 00 00 00
    // | FD FF FF FF (a 64-bit -3 fits in 32 bits) | 9A 99 99 99 99 99 B9 3F | 89 67 45 23 01 00 00 00 (it does not)
    const unsigned char bytes[] = {0x01, 0, 0, 0, 0xFE, 0xFF, 0xFF, 0xFF, 0xEF, 0xBE, 0xAD, 0xDE, 0, 0, 0x20, 0x40,
                                   0x01, 0, 0, 0, 0xFD, 0xFF, 0xFF, 0xFF, 0x9A, 0x99, 0x99, 0x99, 0x99, 0x99, 0xB9, 0x3F,
                                   0x89, 0x67, 0x45, 0x23, 0x01, 0, 0, 0};
    CHECK(c.value() == fnv(bytes, sizeof bytes));
    CHECK(c.value() == 0x8F7C114Cu); // computed by a second implementation (Python) from the bytes above
    Checksum again;
    again.add(1).add(2.5f).add(true).add(nnh::Vec2{1, 2});
    CHECK(again.value() == folded_at_compile_time()); // run time = compile time
}

NNH_TEST(checksum_order_matters) {
    Checksum a, b;
    a.add(1).add(2).add(3);
    b.add(3).add(2).add(1);
    CHECK(a.value() != b.value());
    Checksum empty;
    CHECK(empty.value() == 0x811C9DC5u);
}

NNH_TEST(checksum_small_integers_fold_as_32_bits) {
    Checksum as_bool, as_char, as_short, as_int, as_unsigned, as_enum, as_long_long;
    as_bool.add(true);
    as_char.add(static_cast<signed char>(1));
    as_short.add(static_cast<short>(1));
    as_int.add(1);
    as_unsigned.add(1u);
    CHECK(as_bool.value() == as_int.value());
    CHECK(as_char.value() == as_int.value());
    CHECK(as_short.value() == as_int.value());
    CHECK(as_unsigned.value() == as_int.value());
    as_long_long.add(1ll); // a 64-bit type holding a 32-bit value: the same four bytes
    CHECK(as_long_long.value() == as_int.value());
    Checksum five;
    five.add(5);
    as_enum.add(game::Mode::Play);
    CHECK(as_enum.value() == five.value());
    Checksum minus_short, minus_int; // a negative small integer is its value, sign-extended
    minus_short.add(static_cast<short>(-2));
    minus_int.add(-2);
    CHECK(minus_short.value() == minus_int.value());
}

// Review of spec 037: `std::size_t` and `long` have 4 bytes on the 3DS and 8 on a PC, and plain `char` is signed on x86
// and unsigned on ARM. A sum must not depend on that: integers fold by value, plain char as unsigned char.
NNH_TEST(checksum_integers_fold_by_value_not_by_size) {
    Checksum as_uint32, as_uint64, as_size, as_long;
    as_uint32.add(std::uint32_t{5});
    as_uint64.add(std::uint64_t{5});
    as_size.add(std::size_t{5});
    as_long.add(5l);
    CHECK(as_uint64.value() == as_uint32.value());
    CHECK(as_size.value() == as_uint32.value());
    CHECK(as_long.value() == as_uint32.value());
    Checksum max32, max64; // the largest 32-bit unsigned value still fits
    max32.add(std::uint32_t{0xFFFFFFFFu});
    max64.add(std::uint64_t{0xFFFFFFFFull});
    CHECK(max32.value() == max64.value());
    Checksum minus32, minus64, min32, min64; // negative values: their 32-bit form, whatever the type's size
    minus32.add(-7);
    minus64.add(std::int64_t{-7});
    min32.add(std::int32_t{-2147483647 - 1});
    min64.add(std::int64_t{-2147483647 - 1});
    CHECK(minus32.value() == minus64.value());
    CHECK(min32.value() == min64.value());
    Checksum wide, wide_bytes; // a value that needs 64 bits: its eight bytes
    wide.add(std::int64_t{-2147483647} - 2);
    const unsigned char eight[8] = {0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF};
    wide_bytes.add_bytes(eight, sizeof eight);
    CHECK(wide.value() == wide_bytes.value());
    Checksum plain_char, unsigned_char; // a byte of UTF-8 text: the same sum on x86 and ARM
    plain_char.add(static_cast<char>(0xE9));
    unsigned_char.add(static_cast<unsigned char>(0xE9));
    CHECK(plain_char.value() == unsigned_char.value());
    Checksum wide_enum; // an enum folds as its underlying integer
    wide_enum.add(game::Wide::Minus7);
    CHECK(wide_enum.value() == minus32.value());
}

NNH_TEST(checksum_zero_signs_differ) {
    Checksum plus, minus;
    plus.add(0.0f);
    minus.add(-0.0f);
    CHECK(plus.value() != minus.value());
}

NNH_TEST(checksum_nans_fold_as_one) {
    Checksum pc_nan, console_nan, payload_nan, canonical;
    pc_nan.add(nan_with(0xFFC00000u));      // what 0/0 is on x86
    console_nan.add(nan_with(0x7FC00000u)); // the 3DS's default NaN
    payload_nan.add(nan_with(0x7F800001u)); // a signalling one with a payload
    canonical.add(std::uint32_t{0x7FC00000u});
    CHECK(pc_nan.value() == console_nan.value());
    CHECK(payload_nan.value() == console_nan.value());
    CHECK(console_nan.value() == canonical.value());
    Checksum inf, big; // infinities are ordinary values
    inf.add(std::numeric_limits<float>::infinity());
    big.add(std::uint32_t{0x7F800000u});
    CHECK(inf.value() == big.value());
    Checksum d1, d2, d3;
    d1.add(std::numeric_limits<double>::quiet_NaN());
    d2.add(-std::numeric_limits<double>::quiet_NaN());
    d3.add(std::uint64_t{0x7FF8000000000000ull});
    CHECK(d1.value() == d2.value());
    CHECK(d1.value() == d3.value());
}

NNH_TEST(checksum_feeds_a_game_struct) {
    const game::Ship ship;
    Checksum whole, by_hand;
    whole.add(ship);
    by_hand.add(true).add(3.5f).add(-2.0f).add(7);
    CHECK(whole.value() == by_hand.value());
    Checksum vec, parts;
    vec.add(nnh::Vec2{1.0f, 2.0f});
    parts.add(1.0f).add(2.0f);
    CHECK(vec.value() == parts.value());
}

NNH_TEST(checksum_bytes_equal_integers) {
    const unsigned char bytes[8] = {0x78, 0x56, 0x34, 0x12, 0xF0, 0xDE, 0xBC, 0x9A};
    Checksum raw, ints;
    raw.add_bytes(bytes, sizeof bytes);
    ints.add(std::uint32_t{0x12345678u}).add(std::uint32_t{0x9ABCDEF0u});
    CHECK(raw.value() == ints.value());
    CHECK(raw.value() == fnv(bytes, sizeof bytes));
    Checksum none;
    none.add_bytes(nullptr, 0);
    CHECK(none.value() == 0x811C9DC5u);
    Checksum text; // the classic FNV-1a test vector
    text.add_bytes("a", 1);
    CHECK(text.value() == 0xE40C292Cu);
}

NNH_TEST(hex8_prints_eight_upper_case_digits) {
    CHECK(std::strcmp(nnh::hex8(0x6056F862u).text, "6056F862") == 0);
    CHECK(std::strcmp(nnh::hex8(0x0000001Au).text, "0000001A") == 0);
    CHECK(std::strcmp(nnh::hex8(0).text, "00000000") == 0);
    CHECK(std::strcmp(nnh::hex8(0xFFFFFFFFu).text, "FFFFFFFF") == 0);
    static_assert(nnh::hex8(0xABCDEF01u).text[0] == 'A' && nnh::hex8(0xABCDEF01u).text[8] == '\0');
}
