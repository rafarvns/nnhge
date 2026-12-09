# texture pixels — textures made and changed in code

Header: `<nnh/texture_pixels.hpp>` · Spec: [039](../../specs/039-cached-text-and-dynamic-textures/spec.md) ·
Plan: [039](../../specs/039-cached-text-and-dynamic-textures/plan.md) · Decision: D69
([decisions.md](../architecture/decisions.md)) · Example: [`examples/pixels`](../../examples/pixels/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): names and behaviour may change in a minor
release. `<nnh/texture.hpp>` is unchanged: a texture made here is an ordinary `nnh::Texture`.

A texture from pixels the game computes, and a rectangle of its pixels replaced later: a twinkle, a minimap, a palette
strip, a damage mask, a star field where each star samples its own texel — no file per state.

```cpp
#include <nnh/texture_pixels.hpp>

std::uint32_t dots[8 * 8] = {};                              // RGBA8, row-major, top row first
nnh::Texture star = nnh::create_texture(8, 8, dots).value(); // load time: it allocates GPU memory

// in a frame (update or draw):
dots[3 * 8 + 4] = 0xFFFFFFFF;
nnh::update_texture(star, {0, 0, 8, 8}, dots);               // every draw of this frame shows it
nnh::gfx::draw(nnh::Screen::Top, star, {100, 60}, {.scale = {4, 4}});
```

## Making a texture

`create_texture(width, height, rgba = nullptr)` takes 4 bytes a pixel (R, G, B, A), row-major, top row first; null
makes every pixel transparent. It follows `load_texture`'s rules exactly: sides powers of two from 8 to 1024
(`InvalidArgument` otherwise), one slot of `AppConfig::gfx.max_textures` (`LimitReached` when they are all in use),
`width × height × 4` bytes of linear memory under the `textures` tag (`Corrupted` when the GPU memory is gone),
`Unsupported` before `nnh::init()`. Make textures at load time: creating one allocates.

## Changing pixels

`update_texture(texture, rect, rgba, pitch = 0)` replaces `rect` (whole pixels, inside the texture) with `rect.w ×
rect.h` pixels whose rows are `pitch` bytes apart (`0` = `rect.w × 4`, so a sub-rectangle of a larger image needs its
pitch). It never allocates.

- **What shows it.** Every draw of the current frame — 2D sprites and 3D materials, including draws recorded *before*
  the call: the frame is drawn when it ends. A frame shows the last update of a texture, never part of one; two updates
  in one frame show the second.
- **Where you may call it.** Anywhere on the main thread after `nnh::init()`. Inside a frame (the game's update and draw,
  event handlers, a scene's update and draw) and before the first frame it costs the write only. Between two frames —
  a scene's `on_enter`/`on_exit`, a transition's callbacks — the GPU may still be drawing the frame just submitted, so
  the engine first waits for it (the wait the next frame would do anyway, done earlier), counted in
  `texture_pixel_stats().gpu_waits`. Prefer the frame.
- **Misuse** (FR-15) — a rectangle outside the texture or not in whole pixels, a texture loaded with `load_texture`
  (only textures made in code change; to edit a loaded image, make a texture from its pixels), an empty or stale
  handle, a null `rgba`, a `pitch` below `rect.w × 4` — asserts in Debug and Development and does nothing in Release.
- **Cost.** One write per pixel into the texture's memory in the GPU's tiled order, then a flush of the rows of 8 × 8
  tiles it touched (on the 3DS). Measured on the Old 3DS XL (Development build, 2026-12-08, `examples/pixels`
  `tests/bench.nnhs`, 600 frames with an 8 × 8 and a 64 × 64 update each): an 8 × 8 update 0.0983 ms (worst 0.2122),
  a 64 × 64 one 0.3854 ms (worst 0.5712), **94.1 ns a pixel**, at 60 Hz. So a few thousand pixels a frame cost a few
  tenths of a millisecond.

`texture_pixel_stats()` returns the updates, the pixels and the GPU waits since the program started.

## Platforms

The contract's `texture_update` and `texture_read_alpha` ([platforms.md](../architecture/platforms.md)) do the work:
the 3DS writes the texels in Morton order into the texture's linear memory and flushes the data cache; the simulator
updates the SDL texture and, if a 3D material already read it, the CPU rasteriser's copy. A game that never calls
`create_texture` or `update_texture` links neither (FR-16).
