#pragma once
// PC simulator (spec 039, D69): the coverage a texture_create_alpha() texture was made from, kept as a property of its
// SDL texture (freed with it) so texture_read_alpha() reads exact levels back and texture_update() tells coverage textures
// from RGBA ones. Set by texture_alpha_pc.cpp, read by texture_update_pc.cpp. Internal to the PC platform.

#include <cstdint>

namespace nnh::platform::pc {

inline constexpr const char* kCoverageProperty = "nnh.coverage";

/// width × height coverage bytes follow the header.
struct Coverage {
    int width;
    int height;
    std::uint8_t bytes[1];
};

} // namespace nnh::platform::pc
