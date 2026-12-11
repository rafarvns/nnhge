# Exporting 3D models

How to get a model from Blender (or any tool that writes glTF 2.0) into an NNHGE game. Reference: [mesh.md](../api/mesh.md),
[gfx3d.md](../api/gfx3d.md); format decision [D42](../architecture/decisions.md); spec [026](../../specs/026-3d-foundation/spec.md).

## In short

1. Model with +Y up (Blender's export converts its +Z up for you: keep **+Y Up** checked).
2. Apply transforms you don't want baked twice (Object → Apply → All Transforms is the safest).
3. Use one image texture per material, a **PNG** with power-of-two sides from 8 to 1024, and save it **inside the game's
   assets folder** (beside the model or in a folder like `art/`).
4. File → Export → glTF 2.0: format **glTF Separate (.gltf + .bin + textures)** or **glTF Binary (.glb)** without
   embedded images; Include: selected objects or the scene; Transform: +Y Up; Geometry: UVs, Normals, Vertex Colors
   as needed; turn **Compression (Draco) off**.
5. Put the `.gltf` and its `.bin` (named `<model>.bin` or `<model>_<anything>.bin`, Blender's default) in the assets
   folder, e.g. `assets/models/ship.gltf`. The build converts it to `models/ship.nnhmesh`; load it with
   `nnh::load_mesh("models/ship")`.

Editing the model, its `.bin` or its PNG reconverts only that model.

**What a model costs** (spec 038): each conversion writes one line of numbers to the build folder,
`build/<preset>/<game folder>/nnh_meshes/<model>.nnhmesh.txt` (never packed into the game):

```text
models/ship.gltf: triangles 12, vertices 36 (in the file 36), submeshes 2, bytes 648, radius 1.460
```

Triangles, vertices and submeshes are what `Mesh::triangle_count()`, `vertex_count()` and `submesh_count()` answer at run
time; bytes are the vertex and index data kept in linear memory; each submesh is one submission (a draw's cost on the GPU,
[gfx3d.md](../api/gfx3d.md)). "In the file" counts the model's own vertices: when primitives of different materials share
vertices the converter copies them into each submesh, and the first number grows.

## What is read

The default scene's nodes, their transforms **baked** into one mesh (mirrored nodes keep their faces outward);
triangle primitives (indexed or not); `POSITION`, `NORMAL` (flat normals are made when missing), `TEXCOORD_0`,
`COLOR_0`; each material's `baseColorFactor`, `baseColorTexture`, `alphaMode` (`OPAQUE`, `MASK` → cut-out, `BLEND`),
`alphaCutoff`, `doubleSided` (→ no back-face culling), `KHR_materials_unlit` (→ unlit), and the sampler's filter (no
sampler: linear) and wrap modes. Primitives sharing a material become one submesh.

## What is ignored (the model still builds; the build prints a note)

Skins, animations, morph targets, cameras, lights (`KHR_lights_punctual`), extra texture coordinate sets,
metallic/roughness, normal, occlusion and emissive maps, unknown extensions that aren't required. A rigged character
exports as its rest pose.

## What is refused (`file: reason (at $.json.path)`)

Non-triangle primitives (points, lines, strips), sparse accessors, required extensions it doesn't know (Draco, meshopt,
texture transforms), images inside the file or as data URIs, buffers not named after the model, textures that aren't
PNGs inside the assets folder or break the size rule, more than 65 535 vertices or 32 materials or 8 textures after
merging, malformed or out-of-range data. Split a large level into several models.

## Materials beyond glTF

glTF has no Blinn-Phong specular: converted materials have no highlight. Give one in code with a material override
(`DrawOptions3D::material`, see [gfx3d.md](../api/gfx3d.md)) or build the mesh with `create_mesh` and your own
`Material3D`. glTF has no additive mode either: an engine glow uses a material override with `AlphaMode::Add`.

## Presentation patterns

Spec 040's options (experimental; [gfx3d.md](../api/gfx3d.md#presentation)), as `examples/models`' presentation page
uses them (UP in the showcase):

- **A lock-on reticle** that nothing hides, at its target's depth (right in stereo), the same size at any distance:

  ```cpp
  static const nnh::Material3D reticle{.texture = reticle_id, .alpha = nnh::AlphaMode::Cutout, .lit = false};
  nnh::gfx3d::draw_billboard(nnh::Screen::Top, {.position = target, .size = {24, 24}, .size_in_pixels = true,
                                                .material = &reticle}, {.group = nnh::DrawGroup3D::Overlay});
  ```

- **A halo, sparks, a muzzle flash**: billboards with an additive material; many of one texture in a row cost one
  submission. Reserve them once: `nnh::gfx3d::reserve_billboards(256)`.
- **Trees, flames, beams**: `.facing = nnh::Facing3D::Axis, .axis = {0, 1, 0}` and `.pivot = {0.5f, 1}` (the base at
  the position).
- **A sky**: one sphere (`make_sphere(1, …)`), its material unlit with `cull_back = false`, drawn with
  `{.group = nnh::DrawGroup3D::Background}` at `Transform3D{}` (its model is relative to the camera). Any radius works:
  the engine fits it inside the far plane, so keep the far plane as close as the world needs. A sun is a background
  billboard at a direction (`{.position = {0.35f, 0.25f, -1}}`).
- **Things that pass the camera**: `{.near_fade = 3}` fades them out over the 3 units in front of the near plane
  instead of slicing them. A large surface (a floor, a wall) needs vertices about that far apart:
  `make_plane(40, 40, 32)` has 1.25-unit cells.
- **The far end of rain or streaks**: `{.fade_start = 20, .fade_end = 30}` with a blended or additive material.
- **Fog that hides the far plane** (part B): give the fog the clear colour and end it just before the far plane, so
  scenery melts into the background instead of popping in:

  ```cpp
  const nnh::Color haze{190, 200, 220, 255};
  nnh::gfx::set_clear_color(nnh::Screen::Top, haze);
  nnh::gfx3d::set_fog(nnh::Screen::Top, {.enabled = true, .color = haze, .start = 0.3f * far, .end = 0.95f * far});
  ```

  A marker or a sky drawn in the world keeps its colour with `Material3D::fog = false`; background draws are never
  fogged. Additive glows are fogged towards the fog colour too: opt them out or fade them by distance.
- **The world grey, the hero in colour** (part B): `nnh::gfx3d::set_saturation(nnh::Screen::Top, 0)` and
  `{.saturation = 1}` on the hero's draws. Tween the screen's factor for a "flashback" fade to grey.

A draw that can fade is drawn blended that frame (sorted, no depth write, a cut-out loses its alpha test): keep fading
meshes convex.

## Comfortable stereo

Spec 041's tools (experimental; [gfx3d.md#comfort](../api/gfx3d.md#comfort), [stereo.md](../api/stereo.md)), as
`examples/models`' comfort page uses them (RIGHT in the showcase, `MODELS_SHOT=comfort`):

- **Put the focal plane where the player looks** (the ship, the character): that depth is at the screen, everything
  behind it behind. Say it in pixels: `nnh::gfx3d::set_stereo_intent(cam, 6, 8)` puts depth 6 at the screen and
  infinity 8 px behind at slider 1.
- **Set a limit in front: 8 px** is a good start (`cam.stereo.max_pop_out = 8`). Shots that miss the ship and debris
  that pass the camera then fade out and vanish at the depth where they would stand 8 px out, at every slider position;
  nothing in the game's code changes with the slider. `comfort_depth(cam, slider)` says where that is, if the game
  wants to despawn or steer things there. `max_behind` keeps a deep background in check the same way.
- **Give the HUD a depth just in front of the screen** (−2 to −4 px) so it does not cut through things that come out of
  the screen: `nnh::stereo::set_layer_parallax(nnh::Screen::Top, 12, -3)`. It is clamped to the limit like the 3D.
- **A reticle or a name tag of a fixed pixel size**: a 2D draw at its target's depth, sharp and in the 2D budget —

  ```cpp
  const nnh::ScreenPoint p = nnh::gfx3d::to_screen(cam, target);
  nnh::stereo::ParallaxScope at(nnh::Screen::Top, nnh::gfx3d::parallax(cam, p.depth, 1));
  nnh::gfx::draw(nnh::Screen::Top, reticle, p.pixel, {.pivot = {8, 8}, .layer = 12});
  ```

  A marker that belongs to the world (it shrinks with distance, it is lit or fogged) is an overlay billboard instead
  ([presentation patterns](#presentation-patterns)).
- **Find discomfort without wearing your eyes out**: declare the HUD's rectangles with `gfx3d::set_hud_zones` and read
  `gfx3d::stereo_readout()` (Debug/Development): the frame's largest pop-out, the deepest point, the largest pop-out
  under the HUD and how many frames went past a threshold. Log them and let a `.nnhs` script `expect` them. Large
  scenery reads too near (the readout uses bounding spheres): check `nearest_draw`.
- **Look at depth on any monitor**: `screenshot NAME anaglyph` in a script saves a red/cyan anaglyph and a side-by-side
  pair of the top screen, from the simulator and from a console run; `nnh run models --pc --eye anaglyph` shows it live.

## Moving things in 3D

Spec 042's pieces (experimental; [curve.md](../api/curve.md), [collision3d.md](../api/collision3d.md),
[tween.md](../api/tween.md#3d-values), [data.md](../api/data.md#field-kinds)), as `examples/rail` uses them:

- **A rail, a patrol, a camera path**: write the control points in a data file (`points = [[0, 2, 0], [0, 2, -40],
  ...]`, each component checked by the build), build a `Curve3` once, and move a `CurveCursor` along it at a speed
  in units per second. A speed profile slows it for a set piece without a state machine of your own:

  ```cpp
  rail_ = std::move(nnh::Curve3::create({.points = course.points.begin(), .count = course.points.size()}).value());
  ship_.set_profile({stretches, count});            // {from, speed, accel}
  ship_.advance(rail_);                             // each frame
  const nnh::CurveFrame f = ship_.frame(rail_);
  model.rotation = nnh::look_rotation(f.forward, f.up);
  ```

- **A chase camera**: from the same frame, `cam.position = f.position - f.forward * 9 + f.up * 3.5f` and
  `point_at(cam, f.position + f.forward * 14, f.up)`.
- **Shots that never pass through**: test the whole move of each shot every frame, `segment_cast(before, after,
  view, hit)` against a view of your targets' spheres, with your layer enum as the mask.
- **Touching a 3D thing**: `raycast(gfx3d::screen_ray(camera, pixel), far, view, hit)`. The camera functions measure
  the top screen (400 px): a 2D map on the bottom screen (320 px) can use the middle of a top-sized picture, as the
  example's map does.
- **Doors, pickups, turrets**: tween a `Vec3` position or scale and a `Quat` rotation like a `Vec2`; a rotation
  goes the short way.
- **Models named in data**: `model = "models/drone"` (a `MeshRef`): a misspelt name is a build error with a
  suggestion; `load_mesh(nnh::data::path(marker.model))` at load time.

Everything here is pure logic with the same bits on the PC and the 3DS: a replay or a `.nnhs` script can compare
the ship's place frame by frame.

