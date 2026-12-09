// A texture region's coordinates (mesh_internal.hpp region_uv, spec 040): shared by make_quad and the 3D module's
// billboards, so both read a region the same way. -ffp-contract=off.

#include "mesh/mesh_internal.hpp"

namespace nnh::detail {

void region_uv(Region region, int width, int height, float out[4]) {
    if (region.empty() || width <= 0 || height <= 0) {
        out[0] = out[1] = 0.0f, out[2] = out[3] = 1.0f;
        return;
    }
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    out[0] = static_cast<float>(region.x) / w;
    out[1] = static_cast<float>(region.y) / h;
    out[2] = static_cast<float>(region.x + region.w) / w;
    out[3] = static_cast<float>(region.y + region.h) / h;
}

} // namespace nnh::detail
