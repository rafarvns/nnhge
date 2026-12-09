// PC simulator: textures changed in code (contract nnh/platform/video.hpp texture_update, texture_read_alpha; spec 039
// D69). RGBA rectangles go to SDL_UpdateTexture as given; a coverage texture's rows are expanded to white RGBA (alpha =
// coverage) in a stack row, as texture_alpha_pc.cpp made it, and its kept coverage copy is rewritten too. The CPU
// rasteriser's texels (texels3d_pc.cpp), if read back already, get the same pixels, so 3D materials show the change.

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstring>

#include "nnh/platform/video.hpp"
#include "texture_coverage_pc.hpp"
#include "video3d_pc.hpp"

namespace nnh::platform {
namespace {

pc::Coverage* coverage_of(SDL_Texture* texture) {
    return static_cast<pc::Coverage*>(SDL_GetPointerProperty(SDL_GetTextureProperties(texture), pc::kCoverageProperty, nullptr));
}

} // namespace

void texture_update(TextureHandle handle, int x, int y, int w, int h, const void* pixels, int pitch) {
    auto* texture = reinterpret_cast<SDL_Texture*>(handle);
    if (texture == nullptr || w <= 0 || h <= 0) return;
    const auto* src = static_cast<const std::uint8_t*>(pixels);
    pc::Coverage* coverage = coverage_of(texture);
    if (coverage == nullptr) {
        float tw = 0, th = 0;
        SDL_GetTextureSize(texture, &tw, &th);
        if (x < 0 || y < 0 || x + w > static_cast<int>(tw) || y + h > static_cast<int>(th)) return; // inside only
        const SDL_Rect rect{x, y, w, h};
        SDL_UpdateTexture(texture, &rect, src, pitch);
        pc::texels3d_update(handle, x, y, w, h, src, pitch);
        return;
    }
    if (x < 0 || y < 0 || x + w > coverage->width || y + h > coverage->height) return;
    std::uint8_t row[1024 * 4]; // the widest texture's row
    for (int r = 0; r < h; ++r) {
        const std::uint8_t* a = src + static_cast<std::size_t>(r) * pitch;
        std::memcpy(coverage->bytes + static_cast<std::size_t>(y + r) * coverage->width + x, a, static_cast<std::size_t>(w));
        for (int i = 0; i < w; ++i) {
            row[i * 4 + 0] = row[i * 4 + 1] = row[i * 4 + 2] = 255;
            row[i * 4 + 3] = a[i];
        }
        const SDL_Rect line{x, y + r, w, 1};
        SDL_UpdateTexture(texture, &line, row, w * 4);
        pc::texels3d_update(handle, x, y + r, w, 1, row, w * 4);
    }
}

void texture_read_alpha(TextureHandle handle, int x, int y, int w, int h, std::uint8_t* out, int pitch) {
    auto* texture = reinterpret_cast<SDL_Texture*>(handle);
    const pc::Coverage* coverage = texture != nullptr ? coverage_of(texture) : nullptr;
    for (int r = 0; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            const int sx = x + c, sy = y + r;
            const bool inside = coverage != nullptr && sx >= 0 && sy >= 0 && sx < coverage->width && sy < coverage->height;
            out[static_cast<std::size_t>(r) * pitch + c] =
                inside ? coverage->bytes[static_cast<std::size_t>(sy) * coverage->width + sx] : 0;
        }
    }
}

} // namespace nnh::platform
