#pragma once
// A field of hashed stars (spec 037 FR-2): nothing is stored per star. Where star `i` is after `steps` world steps,
// and how bright it is, come from nnh::hash of a seed, the star's number and the step: the same field on the PC and
// the console, with no generator per star.

#include <cstdint>

#include <nnh/gfx.hpp>
#include <nnh/math.hpp>

inline constexpr int kStarCount = 96;

struct Star {
    nnh::Vec2 position;
    int size;                ///< 1..3 px: nearer stars are bigger and faster
    std::uint8_t brightness; ///< 96..255, changing every 20 world steps
};

/// Star `index` of the field `seed` after `steps` world steps plus `alpha` of the next one (for drawing between steps).
Star star_at(std::uint32_t seed, int index, std::uint32_t steps, float alpha);

/// Draws the field on the top screen.
void draw_stars(std::uint32_t seed, std::uint32_t steps, float alpha);

/// A sum of every star's whole-step state (positions in 1/16 px, sizes, brightness): part of the frame's checksum.
std::uint32_t star_field_sum(std::uint32_t seed, std::uint32_t steps);
