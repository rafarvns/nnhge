// Fake platform: textures changed in code (contract nnh/platform/video.hpp texture_update, texture_read_alpha; spec 039
// D69). The RGBA and coverage copies the fake keeps are rewritten, every call is counted (and counted again when the GPU
// may still draw a submitted frame: core must never do that), and coverage is read back from the copies.

#include <cstring>

#include "fake_internal.hpp"
#include "nnh/platform/video.hpp"

namespace nnh {

void platform::texture_update(TextureHandle texture, int x, int y, int w, int h, const void* pixels, int pitch) {
    platform_fake::State& s = platform_fake::detail::mutable_state();
    ++s.texture_updates;
    if (s.gpu_busy) ++s.texture_updates_while_gpu_busy;
    s.texture_update_pixels += static_cast<std::uint64_t>(w) * static_cast<std::uint64_t>(h);
    s.last_update_texture = texture;
    s.last_update_x = x, s.last_update_y = y, s.last_update_w = w, s.last_update_h = h;
    const auto* src = static_cast<const std::uint8_t*>(pixels);
    int width = 0, height = 0;
    if (std::uint8_t* coverage = platform_fake::detail::alpha_coverage(texture, width, height)) {
        if (x < 0 || y < 0 || x + w > width || y + h > height) return;
        for (int row = 0; row < h; ++row)
            std::memcpy(coverage + static_cast<std::size_t>(y + row) * width + x, src + static_cast<std::size_t>(row) * pitch,
                        static_cast<std::size_t>(w));
        return;
    }
    if (std::uint8_t* rgba = platform_fake::detail::texture_rgba(texture, width, height)) {
        if (x < 0 || y < 0 || x + w > width || y + h > height) return;
        for (int row = 0; row < h; ++row)
            std::memcpy(rgba + (static_cast<std::size_t>(y + row) * width + x) * 4, src + static_cast<std::size_t>(row) * pitch,
                        static_cast<std::size_t>(w) * 4);
    }
}

void platform::texture_read_alpha(TextureHandle texture, int x, int y, int w, int h, std::uint8_t* out, int pitch) {
    ++platform_fake::detail::mutable_state().alpha_reads;
    int width = 0, height = 0;
    const std::uint8_t* coverage = platform_fake::detail::alpha_coverage(texture, width, height);
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            const int sx = x + col, sy = y + row;
            const bool inside = coverage != nullptr && sx >= 0 && sy >= 0 && sx < width && sy < height;
            out[static_cast<std::size_t>(row) * pitch + col] = inside ? coverage[static_cast<std::size_t>(sy) * width + sx] : 0;
        }
    }
}

const std::uint8_t* platform_fake::rgba_texture_pixels(platform::TextureHandle handle, int& width, int& height) {
    return detail::texture_rgba(handle, width, height);
}

} // namespace nnh
