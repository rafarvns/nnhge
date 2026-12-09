// The submission order (pass3d.hpp, FR-19; spec 040 groups): background draws in call order, visible world draws in
// call order for the opaque and cut-out parts, then the blended ones back to front by a bottom-up stable merge sort
// (ties keep call order), then overlays in call order. O(n log n), no allocation. Without groups (or all World) the
// world's part is spec 026's order bit for bit.

#include "gfx3d/pass3d.hpp"

namespace nnh::detail {
namespace {

constexpr std::uint8_t kWorld = 0, kBackground = 1, kOverlay = 2;

std::uint8_t group_of(const std::uint8_t* group, int i) { return group != nullptr ? group[i] : kWorld; }

} // namespace

Order order_draws(const bool* visible, const bool* blended, const float* depth, int count, std::uint16_t* order,
                  std::uint16_t* scratch, const std::uint8_t* group) {
    Order o;
    std::uint16_t* out = order;
    for (int i = 0; i < count; ++i)
        if (visible[i] && group_of(group, i) == kBackground) out[o.background++] = static_cast<std::uint16_t>(i);
    out += o.background;
    for (int i = 0; i < count; ++i)
        if (visible[i] && group_of(group, i) == kWorld) out[o.opaque++] = static_cast<std::uint16_t>(i);
    std::uint16_t* b = out + o.opaque;
    for (int i = 0; i < count; ++i)
        if (visible[i] && blended[i] && group_of(group, i) == kWorld) b[o.blended++] = static_cast<std::uint16_t>(i);
    const int n = o.blended;
    std::uint16_t* src = b;
    std::uint16_t* dst = scratch;
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n; lo += 2 * width) {
            const int mid = lo + width < n ? lo + width : n, hi = lo + 2 * width < n ? lo + 2 * width : n;
            int i = lo, j = mid, k = lo;
            while (i < mid && j < hi) dst[k++] = depth[src[j]] < depth[src[i]] ? src[j++] : src[i++]; // farther first
            while (i < mid) dst[k++] = src[i++];
            while (j < hi) dst[k++] = src[j++];
        }
        std::uint16_t* t = src;
        src = dst;
        dst = t;
    }
    if (src != b)
        for (int i = 0; i < n; ++i) b[i] = src[i];
    std::uint16_t* ov = b + n;
    if (group != nullptr)
        for (int i = 0; i < count; ++i)
            if (visible[i] && group[i] == kOverlay) ov[o.overlay++] = static_cast<std::uint16_t>(i);
    return o;
}

} // namespace nnh::detail
