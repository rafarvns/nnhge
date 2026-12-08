// Nintendo 3DS: textures changed in code (contract nnh/platform/video.hpp texture_update, texture_read_alpha; spec 039
// D69). The texels are written straight into the texture's linear memory in the GPU's layout — 8×8 tiles left to right,
// rows of tiles from the image's top, Morton order inside a tile, as texture_3ds.cpp (GPU_RGBA8, 0xRRGGBBAA) and
// texture_alpha_3ds.cpp (GPU_LA4, 0xF0 | coverage / 17) make them — then the CPU's data cache is flushed for the rows of
// tiles touched, so the GPU reads the new texels. Core calls it only while the GPU uses no submitted frame (D69).

#include <3ds.h>
#include <citro2d.h>

#include "context_3ds.hpp"
#include "nnh/platform/video.hpp"

namespace nnh::platform {
namespace {

/// Offset of pixel (x, y) inside an 8×8 tile (Morton / Z order), indexed by y * 8 + x.
constexpr u8 kMorton[64] = {
    0,  1,  4,  5,  16, 17, 20, 21, 2,  3,  6,  7,  18, 19, 22, 23, 8,  9,  12, 13, 24, 25,
    28, 29, 10, 11, 14, 15, 26, 27, 30, 31, 32, 33, 36, 37, 48, 49, 52, 53, 34, 35, 38, 39,
    50, 51, 54, 55, 40, 41, 44, 45, 56, 57, 60, 61, 42, 43, 46, 47, 58, 59, 62, 63,
};

/// Index of texel (x, y) in a texture `w` texels wide (tiles of 64 texels).
inline u32 texel_index(u32 x, u32 y, u32 w) { return (((y >> 3) * (w >> 3) + (x >> 3)) << 6) + kMorton[((y & 7) << 3) | (x & 7)]; }

} // namespace

void texture_update(TextureHandle texture, int x, int y, int w, int h, const void* pixels, int pitch) {
    C3D_Tex* tex = ctr::texture_of(texture);
    if (tex == nullptr || w <= 0 || h <= 0) return;
    if (x < 0 || y < 0 || x + w > tex->width || y + h > tex->height) return; // inside only (core never asks otherwise)
    const u32 tw = tex->width;
    const auto* src = static_cast<const u8*>(pixels);
    u32 bytes_per_texel = 1;
    if (tex->fmt == GPU_RGBA8) {
        bytes_per_texel = 4;
        auto* dst = static_cast<u32*>(tex->data);
        for (int r = 0; r < h; ++r) {
            const u8* p = src + r * pitch;
            for (int c = 0; c < w; ++c, p += 4) {
                dst[texel_index(static_cast<u32>(x + c), static_cast<u32>(y + r), tw)] =
                    (u32{p[0]} << 24) | (u32{p[1]} << 16) | (u32{p[2]} << 8) | u32{p[3]};
            }
        }
    } else if (tex->fmt == GPU_LA4) {
        auto* dst = static_cast<u8*>(tex->data);
        for (int r = 0; r < h; ++r) {
            const u8* a = src + r * pitch;
            for (int c = 0; c < w; ++c) {
                dst[texel_index(static_cast<u32>(x + c), static_cast<u32>(y + r), tw)] = static_cast<u8>(0xF0u | (a[c] / 17u));
            }
        }
    } else {
        return; // core changes only textures it made (RGBA8 or LA4)
    }
    // The rows of tiles touched are one contiguous run of the texture's memory.
    const u32 tile_row_bytes = (tw >> 3) * 64u * bytes_per_texel;
    const u32 first = static_cast<u32>(y) >> 3, last = static_cast<u32>(y + h - 1) >> 3;
    GSPGPU_FlushDataCache(static_cast<u8*>(tex->data) + first * tile_row_bytes, (last - first + 1) * tile_row_bytes);
}

void texture_read_alpha(TextureHandle texture, int x, int y, int w, int h, std::uint8_t* out, int pitch) {
    C3D_Tex* tex = ctr::texture_of(texture);
    const bool la4 = tex != nullptr && tex->fmt == GPU_LA4;
    const u32 tw = la4 ? tex->width : 0;
    const auto* texels = la4 ? static_cast<const u8*>(tex->data) : nullptr;
    const int th = la4 ? tex->height : 0;
    for (int r = 0; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            const int sx = x + c, sy = y + r;
            const bool inside = la4 && sx >= 0 && sy >= 0 && sx < static_cast<int>(tw) && sy < th; // outside: 0, as the PC
            out[r * pitch + c] =
                inside ? static_cast<u8>((texels[texel_index(static_cast<u32>(sx), static_cast<u32>(sy), tw)] & 0x0Fu) * 17u) : 0;
        }
    }
}

} // namespace nnh::platform
