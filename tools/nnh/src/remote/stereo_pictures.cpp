// Anaglyph and side-by-side pictures (see stereo_pictures.hpp).

#include "remote/stereo_pictures.hpp"

#include <cstring>
#include <utility>

namespace nnh::tool::remote {
namespace {

std::string check(const RgbImage& left, const RgbImage& right) {
    const std::size_t bytes = static_cast<std::size_t>(left.width) * left.height * 3;
    if (left.width == 0 || left.height == 0 || left.rgb.size() != bytes) return "the left eye's picture is empty";
    if (right.width != left.width || right.height != left.height || right.rgb.size() != bytes)
        return "the eyes' pictures differ in size";
    return "";
}

} // namespace

std::string make_anaglyph(const RgbImage& left, const RgbImage& right, RgbImage& out) {
    const std::string error = check(left, right);
    if (!error.empty()) return error;
    RgbImage a = right;
    for (std::size_t i = 0; i < a.rgb.size(); i += 3) a.rgb[i] = left.rgb[i];
    out = std::move(a);
    return "";
}

std::string make_side_by_side(const RgbImage& left, const RgbImage& right, RgbImage& out) {
    const std::string error = check(left, right);
    if (!error.empty()) return error;
    RgbImage s;
    s.width = static_cast<std::uint16_t>(left.width * 2);
    s.height = left.height;
    const std::size_t row = static_cast<std::size_t>(left.width) * 3;
    s.rgb.resize(row * 2 * left.height);
    for (std::size_t y = 0; y < left.height; ++y) {
        std::memcpy(&s.rgb[y * row * 2], &left.rgb[y * row], row);
        std::memcpy(&s.rgb[y * row * 2 + row], &right.rgb[y * row], row);
    }
    out = std::move(s);
    return "";
}

} // namespace nnh::tool::remote
