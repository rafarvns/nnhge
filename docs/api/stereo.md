# stereo — 2D at a stereo depth

Header: `<nnh/stereo.hpp>` · Spec: [041](../../specs/041-stereo-comfort/spec.md) ·
Plan: [041](../../specs/041-stereo-comfort/plan.md) · Decision: D66 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/models`](../../examples/models/main.cpp) (the comfort page)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the exact results may change in
a minor release.

The 3DS's top screen shows depth: with the 3D slider up, everything a frame draws lands on two pictures, one per eye.
3D draws get their depth from the camera ([gfx3d.md#stereo](gfx3d.md#stereo)). 2D draws sit **at screen depth**
unless this header gives them one: a **parallax**, the horizontal separation of the two pictures in pixels at slider
1 — negative in front of the screen, positive behind, 0 (the default) at screen depth. The engine moves the 2D items of
each eye's picture by whole pixels; nothing is drawn twice by the game and the 2D budgets are spent once.

```cpp
#include <nnh/stereo.hpp>

nnh::stereo::set_layer_parallax(nnh::Screen::Top, 12, -3);   // the HUD layer 3 px in front of the screen

// A reticle on a 3D target: its pixel and its depth from the camera.
const nnh::ScreenPoint p = nnh::gfx3d::to_screen(cam, target);
{
    nnh::stereo::ParallaxScope at(nnh::Screen::Top, nnh::gfx3d::parallax(cam, p.depth, 1));
    nnh::gfx::draw(nnh::Screen::Top, reticle, p.pixel, {.pivot = {8, 8}, .layer = 12});
}
```

## Functions

| Call | What it does |
|------|--------------|
| `set_layer_parallax(Screen::Top, layer, pixels)` | layer 0..15 stands at `pixels` (at slider 1); persistent; reset by `nnh::init()`; replaces a `gfx3d::set_layer_depth()` of the layer |
| `layer_parallax(Screen::Top, layer)` | what `set_layer_parallax` set (0 for a layer given a depth, a bad layer or the bottom screen) |
| `reset_layers(Screen::Top)` | every layer back to screen depth (the depth form too) |
| `ParallaxScope at(Screen::Top, pixels)` | draws recorded while it lives carry `pixels` instead of their layer's (sprites, text, shapes, tile layers, particles, a UI's `draw()`); scopes nest, the destructor restores the outer one; stored in 1/16 px |
| `eye_shift(parallax)` | the whole-pixel moves of the two eyes for a parallax already scaled to the slider (below) |
| `kMaxParallax` | 255: the largest \|parallax\| accepted |

The **depth form** of a layer, `gfx3d::set_layer_depth(Screen::Top, layer, view_depth)`, is in
[gfx3d.md](gfx3d.md#2d-at-a-depth): the layer then stands at the parallax of that view depth with the top camera, worked
out again every frame (it follows the camera, the slider and the comfort limits). A single draw takes pixels: turn a
world point's depth into pixels with `gfx3d::parallax(camera, depth, 1)`.

The bottom screen has no stereo: the calls assert there (Release: ignored). A non-finite parallax asserts; one past
`kMaxParallax` asserts and is clamped.

## How a parallax becomes pixels

Each frame that draws two pictures:

1. An item's parallax is its draw's own (a scope) or its layer's, in pixels at slider 1.
2. It is scaled like the 3D picture: by the slider (`system::stereo_slider()`), or by less where `max_behind` caps the
   eye separation (the frame's separation over slider 1's), so `gfx3d::parallax(camera, depth, 1)` stays at that depth
   at every slider position; a depth-form layer is the parallax of its depth at the slider instead.
3. It is clamped to the top camera's comfort limits when they are set: at most `max_pop_out` in front, at most
   `max_behind` behind ([gfx3d.md#comfort](gfx3d.md#comfort)). A layer asked to stand 20 px in front under a limit of 8
   stands 8 px in front.
4. `eye_shift` splits it into whole pixels: `P` = the parallax rounded to the nearest whole number, halves away from
   zero; the left eye moves by `−floor(P / 2)`, the right eye by `P − floor(P / 2)`. The separation is exactly `P`, and
   the right eye takes the odd pixel:

| Parallax at the slider | Left eye | Right eye |
|------------------------|----------|-----------|
| 6 | −3 | +3 |
| 5 | −2 | +3 |
| −5 | +3 | −2 |
| 0.5 | 0 | +1 |
| −0.5 | +1 | 0 |
| 2.49 | −1 | +1 |

Whole pixels keep pixel art and text sharp. The cost: an item drawn at a world point's pixel with that point's parallax
lands within 1.25 px of each eye's `gfx3d::to_screen` (half a pixel from rounding the position, three quarters from the
odd pixel) and its separation within half a pixel of the 3D one.

## When it acts

- **Frames that draw two pictures.** In this version (spec 041 part A) that means frames with 3D draws on the top
  screen, a perspective camera with stereo on, the slider above 0 and a console with the 3D screen. Any other frame is
  one picture and every parallax does nothing: the frame is the same as without this header. Stereo for 2D-only games
  is spec 041's part B.
- **The debug overlay** (debug text, the stats pages) stays at screen depth in both eyes.
- **Budgets**: draws, tiles and particles count once per frame, not per eye.
- **Cost**: with no parallax set, one flag test per frame. With parallaxes, one add per 2D item and per tile quad per
  eye; no extra submission. Memory: 2 bytes per `AppConfig::gfx.max_draws` entry, allocated only with 3D on.
- Shifted 2D at the screen's edge leaves a column of the clear colour on one side in one eye, as any stereo content at
  the edge does: keep a margin or a frame there.

Where to put the HUD and how to mark a 3D target: [the models guide](../guides/models.md#comfortable-stereo).
