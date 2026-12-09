#pragma once
// Pictures of the top screen's depth from its two eyes (spec 041 FR-15, Q7): a red/cyan anaglyph (red = the left eye's
// red, green and blue = the right eye's, as the simulator's F8 view and paper glasses) and a side-by-side pair (left |
// right). Pure; tested in tools/nnh/tests/test_stereo_pictures.cpp.

#include <string>

#include "remote/screen_image.hpp"

namespace nnh::tool::remote {

/// `out` = the anaglyph of `left` and `right`. @return an error (and `out` untouched) when the sizes differ or a
/// picture is empty.
std::string make_anaglyph(const RgbImage& left, const RgbImage& right, RgbImage& out);
/// `out` = `left` and `right` side by side (twice the width). @return an error as make_anaglyph.
std::string make_side_by_side(const RgbImage& left, const RgbImage& right, RgbImage& out);

} // namespace nnh::tool::remote
