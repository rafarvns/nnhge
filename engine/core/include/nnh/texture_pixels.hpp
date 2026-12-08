#pragma once
/// @file nnh/texture_pixels.hpp
/// Experimental in 1.x (docs/api/stability.md): names and behaviour may change in a minor release.
/// Textures made and changed in code (spec 039, decision D69): a texture from RGBA pixels the game computes, and a
/// rectangle of its pixels replaced later — a twinkle, a minimap, a palette strip, a damage mask, with no file per
/// state. See docs/api/texture.md#changing-pixels.
/// @code
/// std::uint32_t dots[8 * 8] = {};                                  // RGBA8, row-major, top row first
/// nnh::Texture star = nnh::create_texture(8, 8, dots).value();     // load time: it allocates GPU memory
/// // ... in a frame (update or draw):
/// dots[3 * 8 + 4] = 0xFFFFFFFF;
/// nnh::update_texture(star, {0, 0, 8, 8}, dots);                   // this frame's draws show it
/// @endcode

#include <cstdint>

#include "nnh/math.hpp"
#include "nnh/result.hpp"
#include "nnh/texture.hpp"

namespace nnh {

/// A texture from RGBA8 pixels (FR-13): `width` × `height`, row-major, top row first, 4 bytes a pixel (R, G, B, A);
/// `rgba` null = every pixel transparent. The same size rule (sides powers of two from 8 to 1024), the same
/// AppConfig::gfx.max_textures count and the same memory (Linear, tag `textures`) as load_texture(). Load time (it
/// allocates GPU memory). Errors: InvalidArgument (a side), LimitReached (max_textures in use), Corrupted (no GPU
/// memory), Unsupported (before nnh::init()).
Result<Texture> create_texture(int width, int height, const void* rgba = nullptr);

/// Replaces `rect` of a texture made by create_texture() with `rgba`: `rect.w` × `rect.h` pixels, rows `pitch` bytes
/// apart (0 = rect.w × 4); `rect` is whole pixels inside the texture. Every draw of the current frame shows the new
/// pixels, in 2D and on 3D materials, including draws recorded before the call; two updates in one frame: the frame
/// shows the last. Allowed anywhere on the main thread after nnh::init(): inside a frame (the game's update and draw,
/// events, a scene's update and draw) and before the first frame it costs the write; between two frames (a scene's
/// on_enter/on_exit, transition callbacks) the engine first waits for the GPU to finish the frame it is drawing (counted
/// in texture_pixel_stats().gpu_waits). No allocation. A rectangle not inside the texture or not whole, a loaded
/// texture, an empty or stale handle, a null `rgba` or a `pitch` below rect.w × 4: an assert in Debug and Development,
/// nothing in Release (FR-15).
void update_texture(Texture& texture, Rect rect, const void* rgba, int pitch = 0);

/// What update_texture() has cost since the program started (FR-14: the numbers of the docs and the benches).
struct TexturePixelStats {
    std::uint32_t updates = 0;   ///< update_texture() calls that wrote
    std::uint64_t pixels = 0;    ///< pixels they wrote
    std::uint32_t gpu_waits = 0; ///< of them, made between two frames: they waited for the GPU first
};
TexturePixelStats texture_pixel_stats();

} // namespace nnh
