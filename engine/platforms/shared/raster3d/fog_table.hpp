#pragma once
// The fog table (spec 040 FR-8, plan D65), shared by the CPU rasteriser (PC, fake) and the 3DS backend so both fog
// from the same numbers. 128 entries: entry i is the fog factor (1 = the surface's own colour, 0 = the fog colour) at
// view depth near + i/128 · (far − near), linear from 1 at `start` to 0 at `end`; then the 128 differences to the next
// entry, the layout citro3d's FogLut_FromArray takes. The 3DS draws a fogged pass in W-buffer mode, where the fog
// unit's index (z-flip) is (d − near)/(far − near) · 128 (proved on the console, spec 040 T8.4); the rasteriser reads
// the table at the same index with the fog unit's storage (values in 11 bits, differences in signed 13 bits, / 2048)
// and mixes as the fog unit does (factor × colour + (1 − factor) × fog, truncated). Pure; -ffp-contract=off.

#include <cstdint>

namespace nnh::raster3d {

inline constexpr int kFogEntries = 128;

/// What a fogged pass needs (the contract's Pass3D fog fields): the fog's start and end and the planes of the
/// pass's projection.
struct FogRange {
    float start = 0;
    float end = 1;        ///< > start
    float near_plane = 0; ///< the table's range: entry 0 at the near plane,
    float far_plane = 1;  ///< entry 128 at the far one (> near_plane)
    friend bool operator==(const FogRange&, const FogRange&) = default;
};

/// The fog factor of linear fog at view depth `depth`: 1 before `start`, 0 past `end`, linear between.
float linear_fog(const FogRange& range, float depth);

/// The table: 128 factors, then 128 differences (entry i + 1 − entry i; the last one to the value at the far plane).
void make_fog_table(const FogRange& range, float out[2 * kFogEntries]);

/// The fog unit's index (0..128) of view depth `depth` (clamped to the planes).
float fog_index(const FogRange& range, float depth);

/// The factor the fog unit reads at `index` (0..128): the stored entry plus its stored difference × the fraction,
/// clamped to 0..1.
float fog_factor(const float table[2 * kFogEntries], float index);

/// One 8-bit channel fogged: factor × c + (1 − factor) × fog, truncated.
std::uint8_t fog_mix(std::uint8_t c, std::uint8_t fog, float factor);

/// A table and the range it was made for: rebuilt only when the range changes (a backend keeps one).
struct FogTable {
    FogRange range{};
    bool made = false;
    float table[2 * kFogEntries] = {};

    /// The table for `range` (made now if it differs from the last one).
    const float* for_range(const FogRange& r) {
        if (!made || !(r == range)) make_fog_table(r, table), range = r, made = true;
        return table;
    }
};

} // namespace nnh::raster3d
