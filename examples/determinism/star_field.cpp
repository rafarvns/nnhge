// The hashed star field (see star_field.hpp).

#include "star_field.hpp"

#include <nnh/checksum.hpp>
#include <nnh/random.hpp>

namespace {

constexpr int kScreenW = 400;
constexpr int kScreenH = 240;

/// Sixteenths of a pixel a star of `size` moves per world step: whole numbers, so the scroll is exact.
constexpr std::uint32_t speed16(int size) { return static_cast<std::uint32_t>(size) * 6u; }

struct Fixed {
    std::uint32_t x16; ///< position in 1/16 px, 0 .. 400 * 16
    int y;
    int size;
    std::uint8_t brightness;
};

Fixed star_fixed(std::uint32_t seed, std::uint32_t index, std::uint32_t steps) {
    Fixed s;
    s.size = 1 + static_cast<int>(nnh::hash(seed, index, 2) % 3u);
    const std::uint32_t start = nnh::hash(seed, index, 0) % (kScreenW * 16u);
    const std::uint32_t moved = (steps * speed16(s.size)) % (kScreenW * 16u);
    s.x16 = (start + kScreenW * 16u - moved) % (kScreenW * 16u); // scrolls left, wraps
    s.y = static_cast<int>(nnh::hash(seed, index, 1) % static_cast<std::uint32_t>(kScreenH));
    // A twinkle that changes every 20 world steps: a third integer in the hash, no state.
    s.brightness = static_cast<std::uint8_t>(96u + nnh::hash(seed, index, 3, steps / 20u) % 160u);
    return s;
}

} // namespace

Star star_at(std::uint32_t seed, int index, std::uint32_t steps, float alpha) {
    const Fixed s = star_fixed(seed, static_cast<std::uint32_t>(index), steps);
    Star out;
    // Between two steps the star is drawn `alpha` of a step further left (for drawing only).
    float x = static_cast<float>(s.x16) / 16.0f - alpha * static_cast<float>(speed16(s.size)) / 16.0f;
    if (x < 0) x += static_cast<float>(kScreenW);
    out.position = {x, static_cast<float>(s.y)};
    out.size = s.size;
    out.brightness = s.brightness;
    return out;
}

void draw_stars(std::uint32_t seed, std::uint32_t steps, float alpha) {
    for (int i = 0; i < kStarCount; ++i) {
        const Star s = star_at(seed, i, steps, alpha);
        const nnh::Color c = nnh::rgb(s.brightness, s.brightness, static_cast<std::uint8_t>(s.brightness / 2 + 127));
        nnh::gfx::fill_rect(nnh::Screen::Top,
                            {s.position.x, s.position.y, static_cast<float>(s.size), static_cast<float>(s.size)}, c);
    }
}

std::uint32_t star_field_sum(std::uint32_t seed, std::uint32_t steps) {
    nnh::Checksum sum;
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(kStarCount); ++i) {
        const Fixed s = star_fixed(seed, i, steps);
        sum.add(s.x16).add(s.y).add(s.size).add(s.brightness);
    }
    return sum.value();
}
