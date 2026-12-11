// The fog table (fog_table.hpp, spec 040 FR-8, D65): shared by the rasteriser and the 3DS backend. The table's layout
// and the storage model come from the part B console spike (T8.4: every probe within 1). -ffp-contract=off.

#include "fog_table.hpp"

#include <cmath>

namespace nnh::raster3d {
namespace {

/// FogLut_FromArray's storage of a value (11 bits, 0x7FF at most), read back as the fog unit does (/ 2048).
float stored_value(float v) {
    if (!(v > 0.0f)) return 0.0f;
    const float scaled = v * 2048.0f;
    return static_cast<float>(scaled < 2048.0f ? static_cast<int>(scaled) : 0x7FF) / 2048.0f;
}

/// The same for a difference (signed 13 bits).
float stored_difference(float d) {
    if (d == 0.0f) return 0.0f;
    float scaled = d * 2048.0f;
    scaled = scaled < -4096.0f ? -4096.0f : (scaled > 4095.0f ? 4095.0f : scaled);
    return static_cast<float>(static_cast<int>(scaled)) / 2048.0f;
}

} // namespace

float linear_fog(const FogRange& r, float depth) {
    if (depth <= r.start) return 1.0f;
    if (depth >= r.end) return 0.0f;
    return (r.end - depth) / (r.end - r.start);
}

void make_fog_table(const FogRange& r, float out[2 * kFogEntries]) {
    float previous = 0;
    for (int i = 0; i <= kFogEntries; ++i) { // as citro3d's FogLut_Exp builds its array
        const float depth = r.near_plane + static_cast<float>(i) / 128.0f * (r.far_plane - r.near_plane);
        const float v = linear_fog(r, depth);
        if (i < kFogEntries) out[i] = v;
        if (i > 0) out[kFogEntries + i - 1] = v - previous;
        previous = v;
    }
}

float fog_index(const FogRange& r, float depth) {
    float z = (depth - r.near_plane) / (r.far_plane - r.near_plane);
    z = z < 0.0f ? 0.0f : (z > 1.0f ? 1.0f : z);
    return z * 128.0f;
}

float fog_factor(const float table[2 * kFogEntries], float index) {
    float i = std::floor(index);
    i = i < 0.0f ? 0.0f : (i > 127.0f ? 127.0f : i);
    const int e = static_cast<int>(i);
    const float f = stored_value(table[e]) + stored_difference(table[kFogEntries + e]) * (index - i);
    return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}

std::uint8_t fog_mix(std::uint8_t c, std::uint8_t fog, float factor) {
    const float v = factor * static_cast<float>(c) + (1.0f - factor) * static_cast<float>(fog);
    return static_cast<std::uint8_t>(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v));
}

} // namespace nnh::raster3d
