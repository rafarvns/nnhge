// Two screenshots compared pixel by pixel (picture_compare.hpp).

#include "remote/picture_compare.hpp"

#include <cstdio>

namespace nnh::tool::remote {

std::string compare_pictures(const RgbImage& a, const RgbImage& b) {
    char text[128];
    if (a.width != b.width || a.height != b.height || a.rgb.size() != b.rgb.size()) {
        std::snprintf(text, sizeof text, "sizes differ: %dx%d vs %dx%d", a.width, a.height, b.width, b.height);
        return text;
    }
    long first = -1, count = 0;
    for (std::size_t i = 0; i + 2 < a.rgb.size(); i += 3) {
        if (a.rgb[i] == b.rgb[i] && a.rgb[i + 1] == b.rgb[i + 1] && a.rgb[i + 2] == b.rgb[i + 2]) continue;
        if (first < 0) first = static_cast<long>(i / 3);
        ++count;
    }
    if (first < 0) return "";
    const std::size_t p = static_cast<std::size_t>(first) * 3;
    std::snprintf(text, sizeof text, "pixel (%ld, %ld): %d,%d,%d vs %d,%d,%d (%ld pixel%s differ%s)", first % a.width,
                  first / a.width, a.rgb[p], a.rgb[p + 1], a.rgb[p + 2], b.rgb[p], b.rgb[p + 1], b.rgb[p + 2], count,
                  count == 1 ? "" : "s", count == 1 ? "s" : "");
    return text;
}

} // namespace nnh::tool::remote
