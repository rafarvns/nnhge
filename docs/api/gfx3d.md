# gfx3d — 3D drawing on the top screen

> Experimental in 1.x: this API may change in a minor release; every change is listed in the [changelog](../../CHANGELOG.md).
> See [stability.md](stability.md).

Header: `<nnh/gfx3d.hpp>` · Spec: [026](../../specs/026-3d-foundation/spec.md) ·
Plan: [026](../../specs/026-3d-foundation/plan.md) · Decisions: [D41, D43, D44](../architecture/decisions.md) ·
Meshes and materials: [mesh.md](mesh.md) · Math: [math3d.md](math3d.md) · Rendering: [rendering.md](../architecture/rendering.md) ·
Example: `examples/models`

> Status: 026a (mono) and 026b (stereo: the 3D slider, per-eye drawing) implemented and checked on the Old 3DS
> ([plan 026](../../specs/026-3d-foundation/plan.md), "Stage 11/12 results" and "Stage 13 results").

A game sets a **3D camera** and **lights** per screen and records **draws of meshes** inside a frame, like 2D. At the
end of the frame the engine culls them, orders them and draws them **between the 2D layers**: layers below the
screen's **world layer** (default 8) first, then the 3D world, then the layers from it up, then the debug pass.

```cpp
nnh::init({.gfx = {.max_draws_3d = 256}});            // 3D is off by default
auto ship = nnh::load_mesh("models/ship");
while (nnh::frame()) {
    nnh::Camera3D cam;
    cam.position = {0, 2, 6};
    nnh::gfx3d::point_at(cam, {0, 0, 0});
    nnh::gfx3d::set_camera(nnh::Screen::Top, cam);
    nnh::gfx3d::draw(nnh::Screen::Top, ship.value(), nnh::Transform3D{.rotation = nnh::quat_axis_angle({0, 1, 0}, t)});
    nnh::gfx::draw_text(nnh::Screen::Top, {4, 4}, "HUD", {.layer = 9}); // above the world
}
```

## Turning 3D on

`AppConfig::gfx.max_draws_3d` (default **0 = off**, up to 4096) reserves, once at `init()`: about **120 bytes per
draw** (heap, tag `gfx3d`), the mesh table (4 KB), and on the 3DS 640 bytes of GPU command buffer per draw plus the top
screen's 24-bit depth target and the right eye's colour and depth target (VRAM, 768 000 B each). With 0 nothing is reserved, meshes can't be made and `draw` asserts. A game that
never calls the 3D functions links none of their code.

## Camera

`Camera3D` is a value: `position`, `rotation` (looks down its −z), `projection` (`Perspective` with `fov_y` in radians,
default 60°, or `Orthographic` with `ortho_height` world units visible), `near_plane` (0.1), `far_plane` (100),
`stereo` (see [Stereo](#stereo)). The aspect is the top screen's 400:240.

| Function | Does |
|----------|------|
| `point_at(camera, target, up)` | turns the camera to look at `target` |
| `set_camera(screen, camera)` / `camera(screen)` | the camera used when the frame ends; an invalid one asserts and is ignored |
| `to_screen(screen, point)` | where a world point lands: pixel ((0, 0) top-left), depth along the view axis, `in_front`, `in_view` |
| `screen_ray(screen, pixel)` | the world ray under a pixel (origin on the camera, unit direction) |
| `to_screen(camera, point)`, `screen_ray(camera, pixel)` | the same for any camera (pure: no engine needed) |
| `to_screen(camera, point, eye, slider)` | where the point lands in one eye's picture at a slider value (stereo) |
| `in_view(camera, sphere, slider)` | the engine's culling test: is a world sphere in the view (either eye in stereo)? |

`to_screen` and `screen_ray` are pure math: the same bits on PC and 3DS (a name tag over a character, picking later).

## Stereo

On a system with `Capability::Stereo3D` (a 3DS other than a 2DS, and the simulator), when the 3D slider
(`nnh::system::stereo_slider()`, [system.md](system.md#the-3d-slider)) is above 0 and the camera is perspective with
`stereo.enabled`, the top screen is drawn **once per eye**. Each eye sits half the eye separation to the side along the
camera's right — separation = slider × `stereo.strength` (world units; 0 = `focal_distance / 20`) — and sees through an
off-axis projection that puts the **focal plane** (`stereo.focal_distance` ahead, default 5) at screen depth: points on it
land on the same pixel in both eyes, nearer ones in front of the screen, farther ones behind. With the defaults and a
60° view, a point at infinity is about 10 px apart between the eyes at slider 1.

| `StereoSettings` | Default | Meaning |
|------------------|---------|---------|
| `enabled` | true | false: this camera always draws one picture |
| `strength` | 0 | eye separation at slider 1, world units; 0 = `focal_distance / 20` (≥ 0) |
| `focal_distance` | 5 | distance ahead that appears at screen depth (> 0) |
| `max_pop_out` | 0 | spec 041: nothing stands further in front of the screen, pixels at the current slider; 0 = no limit ([Comfort](#comfort)) |
| `max_behind` | 0 | spec 041: infinity at most this far behind the screen (caps the separation); 0 = no limit |
| `comfort_fade` | 2 | spec 041: 3D fades out over this many pixels of parallax before `max_pop_out` (≥ 0) |

- **One picture** when the slider is at 0, on a 2DS, for orthographic cameras (no 3D depth for them), with
  `stereo.enabled = false`, and in frames without 3D draws: nothing extra is spent.
- **2D in stereo** (FR-15): the 2D layers below and above the world and the debug pass are drawn in both eyes, at
  screen depth unless a layer or a draw is given a depth ([2D at a depth](#2d-at-a-depth)). Tile and particle budgets
  are spent once per frame, not per eye.
- **Culling** keeps a draw when either eye sees it; blended draws are sorted once by the centre camera, so both eyes
  draw them in the same order. `stats().eyes` is 2 and `triangles[0]`/`[1]` count each eye.
- `to_screen(screen, point)` answers for the centre camera (the HUD sits at screen depth); `to_screen(camera, point,
  eye, slider)` gives one eye's pixel, and `in_view(camera, sphere, slider)` the culling decision — both pure, the same
  bits on PC and 3DS (the example's `3d-stereo` golden `B3550D40`).
- Invalid stereo values (a negative strength, a focal distance ≤ 0, not finite) make `set_camera` assert and keep the
  previous camera.
- **Comfort**: the defaults (focal 5, strength focal / 20) were judged comfortable on an Old 3DS XL at slider ½ and 1,
  with a modest depth at slider 1; a game that wants more depth raises `stereo.strength`. Keep what the player looks
  at near the focal distance, and see [Comfort](#comfort) for the limits the engine can keep.
- **Cost**: the 3DS draws the top screen's 2D and 3D twice (the per-draw GPU and submission cost doubles; recording and
  culling are done once): on an Old 3DS XL 256 small draws take 51 ms a frame in stereo against 28 ms in mono, while
  6 000 triangles still run at 60 Hz.
- **The simulator**: F6/F7 move its slider, F8 shows the left eye, the right eye or a red/cyan anaglyph
  ([simulator.md](simulator.md#the-3d-slider-and-the-eyes)); `nnh run --script` sets the slider with `slider V`
  ([testing-on-the-console.md](../guides/testing-on-the-console.md)); `screenshot NAME anaglyph` saves both eyes, a
  red/cyan anaglyph and a side-by-side pair, and `nnh run --pc --eye left|right|anaglyph` picks what the window shows
  ([nnh-tool.md](../guides/nnh-tool.md)).

### The numbers of stereo

Spec 041 (experimental). For a perspective camera on the 400 × 240 top screen, at slider `s`:

- `K = 120 / tan(fov_y / 2)` — pixels per world unit at view depth 1 (207.8 for 60°);
- the separation `e = s × strength` (world units), capped by `max_behind` (below);
- the **parallax** of view depth `d`: `p(d) = K × e × (1 / focal_distance − 1 / d)` pixels — 0 on the focal plane,
  positive behind the screen, `K e / focal` at infinity (10.39 px with the defaults at slider 1), and without bound in
  front (−34 px one unit from the camera with the defaults).

| Function | Gives |
|----------|-------|
| `view_depth(camera, point)` | a world point's depth along the view axis (`to_screen(camera, point).depth`) |
| `parallax(camera, depth, slider)` | the separation of that depth in pixels; exactly the per-eye `to_screen` difference of a point on the view axis; 0 in a one-picture frame |
| `depth_at_parallax(camera, pixels, slider, depth)` | the inverse; false (depth untouched) when no depth has it: at or past infinity's parallax, one picture, orthographic |
| `pixels_per_unit(camera, depth)` | `K / depth` (orthographic: `240 / ortho_height`) |
| `visible_size(camera, depth)` | the width and height in world units the screen shows at that depth |
| `set_stereo_intent(camera, screen_depth, max_infinity)` | `focal_distance = screen_depth` and the strength that puts infinity `max_infinity` px behind at slider 1 |
| `comfort_depth(camera, slider)` | where `max_pop_out` acts (below); 0 when it acts nowhere |

All of them are pure and need no `init()`: a game's host tests can use them, and they give the same bits on the PC and
the 3DS (they include the camera's limits). `depth_at_parallax` round-trips `parallax` within 1e-4 of the depth up to
40 units (far depths amplify the pixel's rounding by d² / (K e): compare those in pixels).

### 2D at a depth

A top-screen 2D layer, or the draws of a scope, can stand in front of or behind the screen:
[stereo.md](stereo.md) (`<nnh/stereo.hpp>`, pixels at slider 1). The depth form is here:
`set_layer_depth(Screen::Top, layer, depth)` puts layer 0..15 at the parallax of view depth `depth` with the top
camera, worked out each frame (0 = screen depth again; replaces a `stereo::set_layer_parallax` of the layer). Both forms
act in frames that draw two pictures and are clamped to the comfort limits.

### Comfort

Spec 041 (experimental; D67). The comfort limits are in pixels of separation **at the current slider** (what the
player feels), so one number holds at every slider position. Both are 0 (off) by default: stereo then draws exactly as
before.

- **`max_pop_out`** — nothing stands further in front of the screen. In a stereo frame the engine computes the
  **comfort depth** `d_L`, the view depth whose parallax is `−max_pop_out` (`comfort_depth()`). Each eye's projection
  uses `d_L` as its near plane, so nothing nearer is drawn; before it, every world and overlay draw (billboards
  included) gets [the near fade](#fades) moved out: alpha 0 at `d_L`, 1 where the parallax is `comfort_fade` pixels
  milder (at the focal plane when `comfort_fade ≥ max_pop_out`). A draw's own `near_fade` is kept when it ends farther.
  A draw the comfort fade can bite is drawn blended that frame (spec 040's rule); one it can't is untouched. Background
  draws are not faded (they sit at infinity). The separation never changes for this limit. When `d_L` is not beyond the
  camera's near plane the limit can't be reached and does nothing.
- **`max_behind`** — the frame's separation is capped so that infinity's parallax is at most `max_behind` pixels. It
  depends only on the slider and the camera, never on what is drawn; at high slider values the whole picture's depth
  is scaled down.
- **2D** at a depth is clamped to `[−max_pop_out, max_behind]` each frame.
- At slider 0 (one picture) the limits do nothing: the mono picture is the picture without them.
- A large triangle that crosses the fade can't reach alpha 0 inside it (the fade is per vertex): the cut at `d_L` still
  keeps the limit, with a hard edge there. Subdivide near geometry for a soft one.
- The near plane moving out never loses depth precision; a background mesh scaled into the frustum stays far beyond
  `d_L`.
- Negative or non-finite limits make `set_camera` assert and keep the previous camera.

**The readout** (Debug and Development; Release keeps the calls and reads zeros). `stereo_readout()` returns last
frame's `StereoReadout`: whether it drew two pictures (`stereo`), the most negative (`nearest`) and most positive
(`farthest`) parallax of the visible 3D draws and which draws they were (`nearest_draw`, `farthest_draw`: the index
in the frame's call order of draws and billboards). The estimate comes from each draw's bounding sphere: the nearest
point of the sphere, no nearer than the cut (`max(near_plane, d_L)`), and its farthest point; background draws read
infinity's parallax. It is conservative — a large mesh such as baked scenery reads too near; a game can look at
`nearest_draw` and leave such draws out of its own checks. 2D at a depth is not counted (its numbers are the game's).

`set_hud_zones(Screen::Top, zones, count, threshold)` declares up to 4 screen rectangles where the HUD sits; nothing is
drawn or changed. The readout then also reports the most negative parallax of a draw in front of the screen whose
sphere's screen rectangle (at its nearest depth, widened by half its parallax: what either eye sees; the whole screen
when it reaches the cut) overlaps a zone
(`under_zone`, `zone_nearest`, `zone_draw`) and counts the stereo frames since the call (`frames`) and those whose
`zone_nearest` was below `−threshold` (`frames_over`). More than 4 zones assert (4 kept). The overlay's Stats page shows
a line `stereo -9.8#3 +10.4#0 hud -1.5 7/100` (nearest#draw, farthest#draw, and with zones: under the HUD, frames over /
frames).

## Lights

`set_lighting(screen, lighting)`: an `ambient` colour and up to 4 `Light3D`s (`count`), each `Directional` (`vector`
points towards the light) or `Point` (`vector` is its position, falloff (1 − d/range)², zero at `range`). Lights are
given in world space. Default (nothing set): ambient 0.3 grey and one white directional light from the upper front
left. More than 4 asserts (clamped in Release).

## Drawing

`draw(screen, mesh, model, options)` with a `Mat4` (affine: bottom row 0, 0, 0, 1) or a `Transform3D`.
`DrawOptions3D`: `submesh` (−1 = all), `material` (replaces every drawn submesh's material; copied at the call),
`tint` (multiplies the base colour). Recording costs a few microseconds and allocates nothing; draws past the capacity
are dropped, counted and assert. Misuse — outside a frame, 3D off, the bottom screen (3D there is a follow-up), an empty
or destroyed mesh, a submesh out of range, a non-finite or non-affine matrix, an out-of-range material value — asserts
in Debug/Development and records nothing (or clamps) in Release.

## Presentation

Spec 040 (experimental; [decisions D64 and D65](../architecture/decisions.md)): small options that make a 3D world
look right. Each is off by default; with none used a frame records, orders and submits exactly as before. Demo:
`examples/models` presentation page (UP in the showcase), guide [models](../guides/models.md#presentation-patterns).
Part A (groups, additive, fades, billboards) passed its console checks on an Old 3DS XL (2026-12-08: `presentation.nnhs`,
probes mono and stereo, self-check `02D1A0A8`); the costs are under [Costs](#costs). Part B ([fog and
saturation](#fog-and-saturation)) is implemented; its console checks are pending.

### Draw groups

`DrawOptions3D::group`:

- `World` (default): as above — opaque and cut-out parts in call order, then blended and additive back to front.
- `Background`: drawn **first**, depth neither tested nor written. Its model is **relative to the camera's position**:
  only the camera's rotation moves it on the screen. Core scales it uniformly about the eye so its bounding sphere fits
  inside 0.9 × the far plane (the picture doesn't change), so a sky sphere of any radius is never cut by the far plane,
  hides nothing, and sits at the parallax of infinity in stereo. Never culled; takes no fade (asserts). A sky is a
  sphere or box seen from inside: give its material `cull_back = false`. Light it with ambient and directional lights
  only, or leave it unlit (point lights and highlights use the world's view). To put a 2D label on a sky point, use
  `to_screen(camera, camera.position + direction × far_plane)`.
- `Overlay`: drawn **last**, in call order, depth neither tested nor written: no 3D draw hides it, the later of two
  overlays is on top whichever is nearer. It keeps its world position, so its size, perspective and stereo parallax
  are those of its depth. 2D layers above the world layer still cover it.

### Additive blending

`AlphaMode::Add` (in `<nnh/mesh.hpp>`): the surface colour × its alpha is **added** to what is behind, clamped. Drawn
with the blended draws (back to front), depth tested, not written — glows over a bright planet brighten it. Any mesh,
material override or billboard may use it.

### Fades

Per draw, in view depth (what `ScreenPoint::depth` reports):

- `near_fade = d` (> 0): alpha 0 at the near plane rising to 1 at `near + d` — things that pass the camera fade
  instead of being sliced.
- `fade_start < fade_end`: alpha 1 at `fade_start` falling to 0 at `fade_end` — the far end of streaks or rain.

The factor is computed per **vertex** and interpolated (the 3DS's vertex shader and the simulator do the same), so a
large mesh crossing a fade needs vertices about the fade's length apart (`make_plane` subdivisions). A draw whose
bounding sphere can reach a fade's range this frame is drawn **blended** that frame (sorted back to front, no depth
write), even with an opaque or cut-out material (a cut-out loses its alpha test while it fades: its soft-edged texels
show semi-transparent); otherwise exactly as without the fade. A concave mesh drawn blended may show its own far side:
prefer convex meshes near the camera. Invalid values (negative, not finite,
`fade_end ≤ fade_start` when set, any fade on a background draw) assert and record nothing in Release.

### Billboards

```cpp
nnh::gfx3d::reserve_billboards(256);            // load time: records + two vertex buffers (linear memory)
...
nnh::gfx3d::draw_billboard(Screen::Top, {.position = p, .size = {0.5f, 0.5f}, .texture = spark_id});
nnh::gfx3d::draw_billboard(Screen::Top, {.position = target, .size = {16, 16}, .size_in_pixels = true,
                                         .material = &reticle}, {.group = nnh::DrawGroup3D::Overlay});
```

A `Billboard` is a camera-facing quad at a world point: `size` in world units, or in screen pixels with
`size_in_pixels` (the same size at any distance; its depth, and so its parallax and order, stay its position's),
`texture` (then unlit, cut-out at 128, both faces) or `material` (copied; vertex colours on), a texture `region`,
`tint`, `rotation` about the view axis and `pivot` (0..1 from the top-left). `Facing3D::Screen` is parallel to the
picture; `Facing3D::Axis` turns only about `axis` (trees, flames, beams; an axis along the view falls back to Screen).
In stereo both eyes use the centre camera's orientation: a billboard is flat at its position's depth.

A billboard is a 3D draw like the others: culled by its sphere, placed in the group its material and `options.group`
give (fades apply by its world depth), counted in `stats().draws` and against `AppConfig::gfx.max_draws_3d`, and past
the reservation dropped and counted (`dropped_total`). **Consecutive billboards in the order with the same material,
group and fade settings are one submission**: core writes their quads at the frame's end into one of two dynamic
meshes (alternated by frame) and draws them as one index range (blended ones back to front within it). Different
tints don't split a batch (the tint rides on the vertex colours); a mesh draw between them does; a background billboard
(position relative to the camera) is always alone; a run ends where its billboards would spread over more than 256 ×
its smallest quad (positions are quantised over a run's bounds: the step stays under 1/256 of a quad). A billboard's
`region` should lie inside its texture (texture coordinates outside 0..1 are clamped, not repeated). Without `reserve_billboards()`, `draw_billboard` asserts.
`reserve_billboards(0)` frees; a new reservation replaces the old one (not while billboards are recorded this frame);
`Unsupported` with 3D off. Memory per reserved billboard: 104 B heap + 184 B linear (two buffers of 4 vertices of 20 B
and 6 indices).

For a game's own lit or shaped quad: `make_quad()` ([mesh.md](mesh.md#making-meshes)) and
`facing_rotation(camera, position, facing, axis)`, the rotation that turns it as `draw_billboard` would.

### Fog and saturation

Spec 040 part B ([D65](../architecture/decisions.md)):

```cpp
nnh::gfx::set_clear_color(Screen::Top, haze);                       // fog matched to the clear colour
nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = haze, .start = 20, .end = 60});
nnh::gfx3d::set_saturation(Screen::Top, 0);                         // the world grey ...
nnh::gfx3d::draw(Screen::Top, ship, ship_pose, {.saturation = 1});  // ... the ship in colour
```

- **Fog** (`Fog3D`, `set_fog(screen, fog)`, `fog(screen)`): each pixel is mixed towards `color` by its **view depth**:
  its own colour up to `start`, the fog colour from `end` on, linear between — lit and unlit, opaque, cut-out, blended
  and additive alike (additive glows fog towards the fog colour too: give them `fog = false` or a distance fade). An
  opaque draw stays opaque: fog adds no sorting. A material with **`Material3D::fog = false`** is never fogged (a
  marker, a sky that isn't a background draw); **background draws are never fogged**. The fog's range is read
  through a 128-entry table over the camera's planes (`near`..`far`; in stereo with `max_pop_out`, each eye's near
  plane, the comfort depth), so a fog that ends far before the far plane uses few entries: keep `far_plane` near
  where the fog ends. Off by default (`enabled = false` costs nothing).
  `end ≤ start` or a value not finite asserts and keeps the previous fog.
- **Saturation** (`set_saturation(screen, 0..1)`, `DrawOptions3D::saturation`): after lighting and texturing, before
  the fog and blending, a draw's colour is mixed towards its grey — `grey = (77 r + 150 g + 29 b + 128) / 256`, then
  `grey + s·(colour − grey)` in 8-bit steps (s as `round(s × 255)`). The screen's factor (1 by default) applies to every
  draw whose own `saturation` is −1 (the default); a draw's value 0..1 overrides it. Outside 0..1 (other than −1) or
  not finite asserts (the draw records nothing in Release; `set_saturation` keeps the previous value). A billboard
  batch shares one saturation (a different one starts a new batch).

On the console the fog is the GPU's fog unit with the engine's table and the pass's depth in W-buffer mode while fog
is on (linear in depth, so the table's entries are evenly spread); saturation takes three more texture-combiner stages
for draws below 1 (draws at 1 keep three stages). The simulator computes the same table, read the same way, per pixel.
Neither adds a shader instruction; see [Costs](#costs) for what they cost.

### How the options combine

| Option | World | Background | Overlay | Billboard (any group) |
|--------|-------|------------|---------|-----------------------|
| Culling | yes | never | yes | yes (its sphere) |
| Near and distance fades | yes | asserts | yes | yes, by its world depth (also sized in pixels) |
| Additive | with the blended draws | drawn first anyway, no depth | in call order | as its group |
| Fog | unless `Material3D::fog = false` | never | unless the material opts out | as its group |
| Saturation | the draw's, else the screen's | the same | the same | the same |
| Stereo | its depth's parallax | infinity's parallax | its depth's parallax | flat at its position's depth |

`stats().submissions`: the platform draws of the frame's first picture — one per drawn submesh, one per billboard
batch (16 billboards of one texture: 1; alternating two materials: 16). A mesh of four submeshes drawn once is 1 draw and
4 submissions (spec 038 AC-6): each submesh costs the GPU what a draw costs. `stats().max_billboards`: the reservation.

## Materials and the shading formula

Each pixel: `surface = texture × vertex colour × base colour`; unlit: `surface`; lit:
`surface.rgb × min(ambient + Σ colourᵢ · max(N·Lᵢ, 0) · attᵢ, 1) + Σ colourᵢ · specular · (N·Hᵢ)^shininess · attᵢ`,
clamped, alpha from the surface; highlights only where N·L > 0. Blinn-Phong per pixel: the 3DS uses the PICA200's
fragment lighting (lookup tables) and texture combiners; the simulator computes the same formula with the same tables.

## Order, depth and transparency

Background draws come first and overlays last ([draw groups](#draw-groups)). Opaque and cut-out parts are drawn first, in call order, with depth test and write. Then the draws with blended
or additive submeshes (and those that can fade this frame), **back to front** by the view depth of their bounding sphere's centre (ties in call order), depth tested
but not written. Triangles inside one blended draw are not sorted. The depth is cleared each frame; 2D drawn before
the world never hides it, 2D drawn after is never hidden by it.

**The world layer**: `set_world_layer(screen, 0..16)` (default 8). With 3D draws in a frame, 2D on layers below it
(text's default layer 0 included) is **under** the world: draw the HUD on layer 8 or above. A frame without 3D draws is
submitted exactly as before (byte-identical).

## Culling

Draws whose world bounding sphere is outside the view are skipped before any GPU work (`stats().culled`). Back faces
are culled per material; triangles crossing the near plane are clipped.

## Stats and debug

`stats()`: draws, culled, dropped, peak, triangles per eye, eyes, meshes and their bytes; the debug overlay shows a 3D
line. `set_debug_draw(true)` (Debug/Development) draws each draw's box and the world axes as 2D lines on layer 15.
`request_probes(screen, eye, points, n)` / `probe_results(out, n)` (Debug/Development): read back up to 32 pixels of the
screen (`Eye::Right`: the right eye's picture of a stereo frame, top screen only; the bottom screen checks the 2D drawn
after the top's 3D pass), read three frame ends after the request, so keep drawing the same picture until
`probe_results` answers — the example's check compares them with the formula; it passes on the PC and on the Old 3DS
(plan 026, "Console run 3"). Its last two scenes (`2d-after-opaque`, top and bottom) check that 2D text drawn after a
pass ending on an opaque material is still blended.

## Determinism and tolerance

Everything a game reads (math, `to_screen`, `screen_ray`, culling, order, stats) gives the same values on PC and 3DS.
Pixels are each backend's: the simulator's CPU rasteriser (D41) gives the same PNG bytes on every PC (golden hashes),
the console's are close: probes at least 2 px from an edge within ±2 per channel (flat, nearest-textured), ±3
(blended), ±10 (lit) — proposed values, confirmed by the first console run. Spec 040 (passed on the Old 3DS XL, 2026-12-08):
additive ±3, faded pixels ±6 (the PICA200's 24-bit vertex floats), the rest as above. `facing_rotation` and the
billboards' placement are pure core math: the same bits everywhere (the presentation page's self-check `02D1A0A8`).
Part B: fogged pixels ±3 of the fog unit's model (the console's spike came within 1: 2026-12-11); saturated pixels ±3
of the reference applied to the same draw's colour at saturation 1 (the spike: within 2).

## Costs

Old 3DS targets (AC-8, measured by `examples/models` bench mode, results in [plan 026](../../specs/026-3d-foundation/plan.md)):
12 000 textured lit triangles at 60 Hz, 256 draws with the CPU's share under 4 ms, 512 recorded and culled draws under
1 ms, three full-screen blended planes at 60 Hz; in stereo 6 000 triangles at 60 Hz and 256 draws with the CPU's share
under 7 ms. Measured budgets (console + ≈ 25 %): stereo throughput at 60 Hz, stereo draws a frame under 63.8 ms with
the CPU's share under 25.8 ms (mono: 35.5 and 14.8 ms). The simulator doesn't
model the PICA200's speed.

Console run 2 (Old 3DS XL, 2026-11-25, after the optimisation round): 12 000 triangles and the fill case hold 60 Hz;
each small draw costs about 110 µs of frame time — recording ≈ 12 µs, submission ≈ 34 µs, the GPU ≈ 63 µs, which run
one after the other within a frame — so 256 separate draws take ≈ 28 ms. Running the CPU beside the GPU was tried and
dropped (the Old 3DS's CPU slows down beside it; D47). Budgets (measurement + ≈ 25 %): 256 draws at a frame average
under 35.5 ms with the CPU's share under 14.8 ms; 512 recorded and culled draws under 8.8 ms of CPU. Draw fewer, larger meshes where you
can; consecutive draws with the same mesh and material are the cheapest (the vertex buffer, texture and colour aren't
sent again).

These numbers predate spec 038's probe. Spec 038 part B re-measures every number of this section with its headroom probe
on named bench cases (the empty frame's floor, a small draw, a submesh, consecutive draws, full screens of opaque and
blended pixels, the second eye, text over 3D), CPU and GPU apart, each with its case and date, and replaces the 110 µs
above or keeps it with the conditions that explain it (the first game measured about 60 µs for a small draw). Until then
read them as their own conditions: separate meshes, mono.

Spec 040 (presentation, AC-10), measured on an Old 3DS XL in a Development build on 2026-12-08 with
`examples/models/tests/presentation_bench.nnhs` (600 frames a case; `sub` is the frame's whole `gfx submit` scope,
the ship and the page included, not the case alone):

| Case (bench line) | Mono: missed, sub | Stereo: missed, sub | Submissions |
|-------------------|-------------------|---------------------|-------------|
| `billboards 64 one texture` | 0/600, 2.693 ms | 0/600, 3.293 ms | 1 |
| `quads 64 separate` | 0/600, 3.115 ms | 3/600, 5.642 ms | 64 |
| `additive full screen` | 0/600, 1.115 ms | 0/600, 1.613 ms | 3 |
| `background sphere` | 0/600, 0.934 ms | 0/600, 1.262 ms | 1 |
| `sphere normal` | 0/600, 0.914 ms | 0/600, 1.224 ms | 1 |
| `pages` | 23/600, 1.389 ms | 81/600, 1.930 ms | 4 |

So 64 billboards of one texture are one submission and cost 2.35 ms less submit time than 64 separate quads in stereo
(0.42 ms in mono); the background sphere costs about 0.02–0.04 ms more than the same sphere drawn normally; the page
that uses everything misses slots (23 of 600 in mono, 81 in stereo). AC-10's targets (64 billboards under 0.5 ms, the
background sphere no dearer, 60 Hz on the pages) are not all met as measured; the maintainer accepted the measured
numbers as their budgets (2026-12-09). CPU per billboard: its corners computed twice (the run's bounds, then the vertices) and four
20-byte vertex writes; with no option used, one branch per record. Spec 040 adds seven instructions per vertex to the
mesh shader (the fade, ×1 when off): spec 026's bench (`tests/bench.nnhs`) still passes its budgets with it (Old 3DS
XL, 2026-12-08: `draws 256` 29.24 ms a frame with the CPU's share 13.278 ms, `cpu 512` 7.754 ms, `draws 256 stereo`
53.31 ms with 22.736 ms, throughput and fill at 60 Hz).

Spec 041 (stereo comfort, AC-9), measured on an Old 3DS XL in a Development build on 2026-12-08 with
`examples/models/tests/comfort_bench.nnhs` (600 frames a case, slider up):

| Case (bench line) | Missed | `gfx submit` | Readout | Submissions |
|-------------------|--------|--------------|---------|-------------|
| `2d flat 256` | 1/600 | 4.835 ms | 0.0374 ms | 16 |
| `2d at depth 256` | 1/600 | 5.293 ms | 0.0380 ms | 16 |
| `readout 64 draws` | 3/600 | 6.094 ms | 0.1191 ms | 64 |

2D at a depth adds no submission and no frame time (both 16.71 ms a frame on average) but about 0.46 ms of submit
time for 256 items; the readout over 64 draws costs 0.119 ms, over the spec's 0.05 ms target. The maintainer accepted
these measured numbers as their budgets (2026-12-09).

Spec 040 part B (fog and saturation, AC-10), measured on an Old 3DS XL in a Development build on 2026-12-11 with
`examples/models/tests/presentation_bench.nnhs` (600 frames a case; `sub` as above; `gpu` = the GPU's busy time per
frame from `profile::frame_parts()`, average / worst). Every case averaged 16.71 ms a frame. Part A's cases, run again
the same day, gave the same picture (mono `pages` 9/600 missed, stereo 71/600; GPU 1.9–2.6 ms mono, 3.3–4.9 ms
stereo).

| Case (bench line) | Mono: missed, sub, gpu | Stereo: missed, sub, gpu | Submissions |
|-------------------|------------------------|--------------------------|-------------|
| `fog page without fog` (backdrop) | 0/600, 1.888 ms, 2.83 / 3.29 ms | 0/600, 3.154 ms, 5.07 / 5.64 ms | 26 |
| `fog full screen` (the same, fogged) | 0/600, 1.892 ms, 2.83 / 3.19 ms | 0/600, 3.183 ms, 5.07 / 5.67 ms | 26 |
| `saturation every draw` | 0/600, 1.884 ms, 2.33 / 2.69 ms | 0/600, 3.150 ms, 4.08 / 4.56 ms | 25 |
| `fog and grey pages` (swapped every frame) | 10/600, 1.641 ms, 2.17 / 2.65 ms | 293/600, 2.671 ms, 3.73 / 4.63 ms | 11 |
| `grey page` | 0/600, 1.380 ms, 1.97 / 2.31 ms | 0/600, 2.160 ms, 3.37 / 4.08 ms | 11 |
| `fog page` | 0/600, 1.827 ms, 2.33 / 2.76 ms | 0/600, 3.059 ms, 4.06 / 4.61 ms | 25 |
| `fog and grey pages every 30 frames` | 0/600, 1.708 ms, 2.16 ms avg | 8/600, 2.779 ms, 3.73 ms avg | 11 |

(The last case's worst GPU time was cut off in the console's log.) Fog on a full screen adds 0.004 ms of submit time
in mono and 0.03 ms in stereo and no GPU time: AC-10's "under 0.3 ms" is met. Saturation on every draw is below what
the bench can tell (its case is the fog page without the backdrop, so its GPU time is lower). Each page alone holds
60 Hz in mono and stereo, the GPU busy at most 5.7 of 16.7 ms. The misses come only from swapping the whole scene every
frame — part A's `pages` too — and are not GPU time: 293/600 in stereo for the fog and grey pages, 8/600 when they swap
every 30 frames (under half a frame per swap). No per-swap cost was found in the backend; the cause is open (a note for
the maintainer). Recorded as measured, not as a budget miss of fog or saturation: a game turns grey or fog on and off
rarely. The pictures' probes (AC-5, AC-6) are `examples/models/tests/fog_grey.nnhs`, passed on the console the same day.
