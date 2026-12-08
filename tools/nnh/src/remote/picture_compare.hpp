#pragma once
// Two screenshots compared pixel by pixel (spec 039 AC-2: `expect-same-picture A B`). Pure; tested in
// tools/nnh/tests/test_picture_compare.cpp.

#include <string>

#include "remote/screen_image.hpp"

namespace nnh::tool::remote {

/// "" when `a` and `b` have the same size and pixels; else the first difference in reading order and how many pixels
/// differ: "pixel (12, 40): 255,255,255 vs 0,0,0 (3 pixels differ)", or the two sizes.
std::string compare_pictures(const RgbImage& a, const RgbImage& b);

} // namespace nnh::tool::remote
