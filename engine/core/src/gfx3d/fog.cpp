// Fog and saturation settings (nnh/gfx3d.hpp set_fog/set_saturation, spec 040 part B, FR-8, FR-11, FR-15, D65): checked
// per screen, read when the frame ends. A fogged pass carries the fog's range and the camera's planes; each backend
// builds the shared table from them (engine/platforms/shared/raster3d/fog_table.hpp). -ffp-contract=off.

#include <bit>

#include "gfx3d/pass3d.hpp"
#include "nnh/assert.hpp"

namespace nnh {
namespace {

bool finite(float f) { return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u; }

int screen_index(Screen s) { return s == Screen::Top ? 0 : 1; }

} // namespace

namespace detail {

void fog_to_pass(const Fog3D& fog, float near_plane, float far_plane, platform::Pass3D& pass) {
    pass.fog = fog.enabled;
    if (!fog.enabled) return;
    pass.fog_color = fog.color;
    pass.fog_start = fog.start;
    pass.fog_end = fog.end;
    pass.fog_near = near_plane;
    pass.fog_far = far_plane;
}

std::uint8_t saturation_byte(float record_saturation, float screen_saturation) {
    const float s = record_saturation >= 0.0f ? record_saturation : screen_saturation;
    const float clamped = s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s);
    return static_cast<std::uint8_t>(static_cast<int>(clamped * 255.0f + 0.5f)); // non-negative: truncation = floor
}

} // namespace detail

namespace gfx3d {

void set_fog(Screen screen, const Fog3D& value) {
    const bool valid = finite(value.start) && finite(value.end) && value.end > value.start;
    if (!valid) {
        NNH_ASSERT(false, "gfx3d::set_fog(): end must be past start, both finite (fog kept)");
        return;
    }
    detail::state3d().fog[screen_index(screen)] = value;
}

Fog3D fog(Screen screen) { return detail::state3d().fog[screen_index(screen)]; }

void set_saturation(Screen screen, float value) {
    if (!finite(value) || value < 0.0f || value > 1.0f) {
        NNH_ASSERT(false, "gfx3d::set_saturation(): 0..1 (kept)");
        return;
    }
    detail::state3d().saturation[screen_index(screen)] = value;
}

float saturation(Screen screen) { return detail::state3d().saturation[screen_index(screen)]; }

} // namespace gfx3d
} // namespace nnh
