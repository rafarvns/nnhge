# Plan 040: 3D presentation: billboards, overlays, fades and blend modes

Status: approved 2026-12-07 (written under the maintainer's delegation of specs 035–042; decisions D64, D65); **part A implemented, console and Linux checks passed** (console 2026-12-08; AC-10's targets not all met, the measured numbers accepted as budgets by the maintainer, 2026-12-09; the part B spikes passed on the console 2026-12-11: fog in W-buffer mode, grey with mask `0x4`); **part B implemented, console and Linux checks passed** (2026-12-11: fog by the fog unit with a shared 128-entry table in a W-buffer pass, saturation by combiner stages 3-5 with mask `0x4`; [reviewed](../../docs/reviews/2026-12-11-spec-040-part-b.md); `fog_grey.nnhs`, `presentation.nnhs` and `presentation_bench.nnhs` PASS on the Old 3DS XL, fog on a full screen +0.03 ms (AC-10 met), costs in gfx3d.md; Linux: GCC 14, 32-bit and ASan unit runs clean)
Spec: [spec.md](spec.md) · Tasks: [tasks.md](tasks.md)

**Part A** (spec Q9) is built now, on the PC, the Linux VM and in the 3DS code: billboards and `make_quad` (FR-1 –
FR-5), additive blending (FR-6), draws over everything (FR-7), fades by distance and near the camera (FR-9, FR-10)
and background draws (FR-12), with FR-13 – FR-16 for them. Its console run (probes, the maintainer's yes/no and the
costs) was done on 2026-12-08 (the yes/no answers are the maintainer's). **Part B** is fog (FR-8) and saturation (FR-11): fixed-function GPU state whose path a console
spike picks first; it is planned here in full and built after the spike.

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | One API in the two experimental 3D headers. Every decision (facing, pixel size, batching, groups, fades, the background's view) is core logic; the backends gain depth state, an additive blend, a per-vertex fade factor and a mesh whose vertices core rewrites. The simulator's rasteriser and the 3DS shader compute the same factor |
| II 3DS constraint | ✅ | Billboards: 48 B per reserved billboard (heap) and 2 × 80 B of vertices + 2 × 12 B of indices (linear) per reserved billboard; 256 billboards ≈ 58 KB. Draw records grow by 12 B (part A). One batch of 64 billboards is one submission (target < 0.5 ms, AC-10, console pending). Nothing allocates in a frame |
| III Build speed | ✅ | No new include in `<nnh/gfx3d.hpp>` or `<nnh/mesh.hpp>` (`Region` comes with `nnh/gfx.hpp`, already included). Four shader instructions and one uniform in `mesh3d.v.pica`; new small `.cpp` files in the core's 3D module |
| IV Event-driven | ✅ | No events: these are draw options, read when the frame ends (query for state). Nothing publishes |
| V No hidden costs | ✅ | No allocation after `reserve_billboards()`; no `virtual`; options are plain members with defaults. With none used, the frame records, orders and submits as today (FR-14: one branch per draw for the group, one per frame for billboards) |
| VI Spec + test first | ✅ | Facing, pixel size, corners, batching, groups, the order, fades and the background's view are pure functions tested first; pixels by the fake platform's rasteriser (`enable_pixels_3d`), screenshots and console probes |
| VII Small files | ✅ | Billboard geometry, recording, batching, fades, background and the order are separate files; `screen_pass.cpp` (108 lines) gives its draw loop to a new `pass_draws.cpp` |
| VIII Documented API | ✅ | Header comments, `docs/api/gfx3d.md` and `mesh.md` (each option with its cost), the models guide's patterns, `examples/models` presentation page |
| IX Clean and legal | ✅ | Own code; PICA200 fog and combiner use from citro3d's documented API (part B); no third-party code |
| X Safe by default | ✅ | Invalid values assert in Debug/Development and record nothing in Release (FR-15); a billboard without a reservation asserts; full capacity drops and counts |
| XI Opt-in, never in the way | ✅ | Every option is off by default; billboards cost nothing until reserved; a 2D game still links no 3D code (the new files are in the 3D module, reached only from 3D calls) |
| XII Keep the promise | ✅ | Additions to the experimental `<nnh/gfx3d.hpp>` and `<nnh/mesh.hpp>` only (listed under `### Experimental`); no stable header changes (the billboard capacity is a call, not an `AppConfig` member); `examples/models` goldens unchanged |

## Design

### Decisions

- **D64 (new, part A):** billboards are draw records whose quads core writes at the frame's end into a per-frame
  vertex buffer the platform owns (a *dynamic mesh*), batched by run in submission order; a draw's group (world,
  background, overlay) chooses its place in the order and its depth state; `AlphaMode::Add`; fades are one
  per-vertex alpha factor, and a draw that can fade this frame is drawn in the blended group; a background draw is
  drawn with the camera's rotation alone, scaled about the eye into the frustum. See
  [decisions.md](../../docs/architecture/decisions.md).
- **D65 (new, part B):** fog by the GPU's fog unit with a table core computes and both backends read, the pass in the
  linear depth mode while fog is on; saturation in three combiner stages after lighting; each with its measured
  fallback, picked by a console spike before it is built.
- D41 holds (the rasteriser stays deterministic: new arithmetic is in the same fixed order, `-ffp-contract=off`).
  D42 holds (the vertex layout is the 20-byte one; billboards use it). D43 holds (3D between the 2D layers at the
  world layer; overlays are still under the layers above it). D47 holds (no CPU work beside the GPU: the quads are
  written before the pass starts).

### The answers in short

Q1 both: `draw_billboard` + `make_quad` + `facing_rotation`; the capacity by `reserve_billboards(n)`. Q2 batching
now. Q3 fog by the fog unit with a shared table, linear depth while on, part B. Q4 per-vertex fades; a draw that can
fade is blended that frame. Q5 a screen factor and a per-draw override, three combiner stages, no flash; part B.
Q6 additive only. Q7 `DrawOptions3D::group = Background`. Q8 overlays last, in call order. Q9 parts A and B as
above. Q10 the table [below](#how-the-options-combine).

### Public API

`<nnh/mesh.hpp>` (experimental additions):

```cpp
enum class AlphaMode : std::uint8_t {
    Opaque, Cutout, Blend,
    Add, ///< spec 040: adds colour × alpha to what is behind; drawn with the blended draws, depth tested, not written
};

struct Material3D {
    // ... unchanged members ...
    bool fog = true; ///< part B (FR-8): false = never fogged (a sky, a marker)
};

/// A rectangle for make_quad() (spec 040 FR-1), in the x/y plane facing +z (towards a default camera).
struct QuadDesc {
    Vec2 size{1, 1};        ///< width and height, > 0
    Vec2 pivot{0.5f, 0.5f}; ///< the point of the quad placed at the origin, 0..1 from its top-left corner
    Region region{};        ///< pixels of material.texture shown; empty = the whole texture (or 0..1 untextured)
    bool two_sided = false; ///< true: the submesh's material draws both faces (cull_back off)
};
/// A quad: 4 vertices, 2 triangles, normals +z, texture coordinates of the region. Load time only (allocates).
Result<Mesh> make_quad(const QuadDesc& quad = {}, const Material3D& material = {});
```

`<nnh/gfx3d.hpp>` (experimental additions):

```cpp
/// Where a draw goes in the 3D pass (spec 040 FR-7, FR-12).
enum class DrawGroup3D : std::uint8_t {
    World,      ///< depth tested; opaque and cut-out in call order, blended and additive back to front
    Background, ///< drawn first: its model is relative to the camera's position, only the camera's rotation moves
                ///< it, never cut by the far plane, hides nothing, at the parallax of infinity; no fades
    Overlay,    ///< drawn last, in call order, without the depth test: hidden by no 3D draw (2D above still covers it)
};

struct DrawOptions3D {
    int submesh = -1;
    const Material3D* material = nullptr;
    Color tint = colors::white;
    // Spec 040 (experimental):
    DrawGroup3D group = DrawGroup3D::World;
    float near_fade = 0;  ///< FR-10: > 0 = alpha 0 at the near plane rising to 1 this far in front of it
    float fade_start = 0; ///< FR-9: with fade_end > fade_start, alpha 1 at fade_start falling to 0 at fade_end
    float fade_end = 0;   ///< (depth along the view axis). A draw that can fade this frame is drawn blended
    float saturation = -1; ///< part B (FR-11): 0 grey .. 1 its colours; −1 = the screen's (set_saturation)
};

enum class Facing3D : std::uint8_t {
    Screen, ///< parallel to the picture (markers, halos, sparks)
    Axis,   ///< turns only about `axis` (flames, trees, beams)
};

/// A camera-facing textured quad at a world point (spec 040 FR-2 – FR-4). Plain value.
struct Billboard {
    Vec3 position{};
    Vec2 size{1, 1};               ///< world units, or screen pixels with size_in_pixels; > 0
    bool size_in_pixels = false;   ///< FR-4: the same size on screen at any distance, depth unchanged
    TextureId texture{};           ///< used when material is null: unlit, cut-out (128), both faces
    const Material3D* material = nullptr; ///< copied at the call (vertex colours on: the tint rides on them)
    Region region{};               ///< pixels of the texture; empty = all
    Color tint = colors::white;
    float rotation = 0;            ///< radians about the view axis (Screen facing only)
    Vec2 pivot{0.5f, 0.5f};        ///< the point of the quad at `position`, 0..1 from its top-left corner
    Facing3D facing = Facing3D::Screen;
    Vec3 axis{0, 1, 0};            ///< Axis facing: the world axis it turns about (non-zero)
};

/// Part B (FR-8): fog towards `color`, from `start` to `end` along the view axis. Off by default.
struct Fog3D {
    bool enabled = false;
    Color color = colors::black;
    float start = 50;
    float end = 100; ///< > start
};

struct Stats3D {
    // ... unchanged members ...
    int submissions = 0; ///< what the GPU received in the frame's first picture: one per drawn submesh, one per
                         ///< billboard batch (spec 038 FR-10 reads the same count)
    int max_billboards = 0; ///< reserve_billboards()'s capacity
};

namespace gfx3d {
/// Reserves `max_per_frame` (1..4096) billboards a frame: their records and two vertex buffers (linear memory on the
/// 3DS). Load time only (allocates); 0 frees. Unsupported with 3D off; OutOfMemory. Billboards also count against
/// AppConfig::gfx.max_draws_3d.
Result<void> reserve_billboards(int max_per_frame);
/// Records a billboard (FR-2): culled, ordered, counted and limited like a draw, in the group its material's alpha
/// mode and `options.group` put it; batched with its neighbours in the order when material, group and fades match.
/// Reads only group, fades and saturation from `options`. Misuse (no reservation, a bad value) asserts and records
/// nothing in Release.
void draw_billboard(Screen screen, const Billboard& billboard, const DrawOptions3D& options = {});
/// The rotation that turns a make_quad() mesh at `position` to face `camera` as draw_billboard() does (FR-3): the
/// centre camera's orientation, whatever the eye. Pure: the same bits everywhere.
Quat facing_rotation(const Camera3D& camera, Vec3 position, Facing3D facing = Facing3D::Screen, Vec3 axis = {0, 1, 0});

/// Part B: the screen's fog (asserts and keeps the previous one when end ≤ start or a value is not finite).
void set_fog(Screen screen, const Fog3D& fog);
Fog3D fog(Screen screen);
/// Part B: the screen's saturation, 0..1 (1 by default); a draw's own value (≥ 0) overrides it.
void set_saturation(Screen screen, float saturation);
float saturation(Screen screen);
} // namespace gfx3d
```

The part B members (`Material3D::fog`, `DrawOptions3D::saturation`, `Fog3D`, `set_fog`, `set_saturation`) are added
in part B, not before, so no option exists that does nothing.

### How a frame draws (the order)

`prepare()` (`screen_pass.cpp`) becomes, with the centre camera:

1. **Billboard geometry** (only when billboards were recorded): each billboard's world size (pixels → units at its
   depth: `px × depth × 2·tan(fov/2) / 240`, orthographic `px × ortho_height / 240`), its corners
   (`billboard_geometry.cpp`) and its sphere (position, the farthest corner).
2. **Cull, fade, blend**: per record, the sphere tested as today (a background record is never culled); its fade
   state (`fades.cpp`: can the near or the far fade be under 1 anywhere on its sphere this frame?); `blended` = a
   blended or additive part, or an active fade.
3. **Order** (`order.cpp`): background records in call order, then world records as today (opaque and cut-out in
   call order, blended and additive back to front, ties in call order), then overlays in call order. `Order` gains
   `background` and `overlay` counts; with neither, the order is today's bit for bit.
4. **Batches** (`billboard_batch.cpp`): a walk over the order marks runs of consecutive billboard records with the
   same material, group and fades; their quads are written, in order, into this frame's dynamic mesh (one of two,
   by frame parity), quantised over the run's bounds like a mesh (D42), the tint as vertex colour, the normal the
   camera's back vector; `mesh_dynamic_written()` once.

Then per eye (`pass_draws.cpp`): background records with the eye's projection and a **rotation-only view scaled
about the eye** (`background.cpp`: `R × S(k)`, `k = 0.9 × far / (|c| + r)` from the record's sphere relative to the
camera, so the mesh lies between the planes; uniform scale about the eye leaves the picture unchanged), `depth = 1`
(no test, no write); then world opaque, world blended, overlays (`depth = 1`). A batch is one `Draw3D` over its index
range with a decode-only model; its other records are skipped. `Stats3D::submissions` counts `draw_3d` calls of the
first picture.

### How the options combine

| Option | World | Background | Overlay | Billboard (any group) |
|--------|-------|------------|---------|-----------------------|
| Culling | yes | never | yes | yes (its sphere) |
| Near fade, distance fade (A) | yes | asserts, ignored | yes | yes, by its world depth (also sized in pixels) |
| Fog (B) | unless `Material3D::fog = false` | never | unless the material opts out | as its group |
| Saturation (B) | the draw's, else the screen's | the draw's, else the screen's | the same | the same |
| Additive | blended group | no depth test anyway | in call order | as its group |
| Spec 041's comfort limit | spec 041's plan | at infinity: never in front | spec 041's plan | spec 041's plan |

### The platform contract (`nnh/platform/video3d.hpp`)

```cpp
struct Material3DGpu { /* ... */ std::uint8_t alpha = 0; /* 0 opaque, 1 cut-out, 2 blend, 3 add (spec 040) */
                       bool fog = true; /* part B */ };

struct Draw3D {
    // ... unchanged members ...
    std::uint8_t depth = 0;          ///< spec 040: 0 tested (written by opaque and cut-out), 1 neither (background, overlay)
    float fade[4] = {0, 1, 0, 1};    ///< alpha × clamp01(z·fade[0] + fade[1]) × clamp01(z·fade[2] + fade[3]),
                                     ///< z = the vertex's view z (negative ahead); {0, 1, 0, 1} = no fade
    float saturation = 1;            ///< part B
};

struct Pass3D { /* ... */ bool fog = false; float fog_color[3]; float fog_far; /* part B: the table's range */ };

/// A mesh whose vertices core rewrites every frame (billboard quads, spec 040): `vertex_capacity` vertices of the
/// 20-byte layout (flags 3) and fixed indices. Load time only. mesh_destroy() frees it.
bool mesh_create_dynamic(std::uint32_t vertex_capacity, const std::uint16_t* indices, std::uint32_t index_count,
                         MeshInfo& out);
/// The memory core writes this frame's vertices into (before begin_3d), then mesh_dynamic_written() with the count
/// (3DS: the data cache flushed). Core alternates two such meshes by frame.
void* mesh_dynamic_vertices(MeshHandle handle);
void mesh_dynamic_written(MeshHandle handle, std::uint32_t vertex_count);
```

The fade factor is linear in view z, so `{k, c}` pairs are: near `k = −1/near_fade`, `c = −near/near_fade` (0 at the
near plane, 1 at `near + near_fade`); far `k = 1/(end − start)`, `c = end/(end − start)`. Core writes `{0, 1}` for a
fade that is off or cannot bite this frame.

### Events introduced

None (draw options; spec IV: query for state).

### Files

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `engine/core/include/nnh/mesh.hpp` | changed | `AlphaMode::Add`, `QuadDesc`, `make_quad`; part B `Material3D::fog` |
| `engine/core/include/nnh/gfx3d.hpp` | changed | `DrawGroup3D`, `DrawOptions3D` members, `Facing3D`, `Billboard`, `Stats3D::submissions`/`max_billboards`, `reserve_billboards`, `draw_billboard`, `facing_rotation`; part B `Fog3D`, `set_fog`, `set_saturation` |
| `engine/core/contract/nnh/platform/video3d.hpp` | changed | `Draw3D::depth`/`fade`, alpha 3, the dynamic mesh calls; part B fog and saturation fields |
| `engine/core/src/mesh/make_quad.cpp` | new | `make_quad` through `create_mesh` (region → uv over the texture's size) |
| `engine/core/src/gfx3d/material_check.cpp` | changed | `Add` in range |
| `engine/core/src/gfx3d/gfx3d_state.hpp` | changed | `DrawRecord` gains group and fades (12 B, in the `flags` bits and three floats); billboard state (records, dynamic meshes, batch marks, parity) |
| `engine/core/src/gfx3d/draw_options_check.hpp/.cpp` | new | FR-15's checks of `DrawOptions3D` and `Billboard`, shared by `draw` and `draw_billboard` |
| `engine/core/src/gfx3d/record.cpp` | changed | stores group and fades |
| `engine/core/src/gfx3d/billboard_record.cpp` | new | `reserve_billboards` (records, the two dynamic meshes and their indices), `draw_billboard` |
| `engine/core/src/gfx3d/billboard_geometry.hpp/.cpp` | new | pure: world size from pixels, the facing basis (screen, axis; degenerate axis → screen), rotation and pivot, corners, sphere, region → uv; `facing_rotation` |
| `engine/core/src/gfx3d/billboard_batch.hpp/.cpp` | new | pure batch marking over an order; writing a run's quads quantised (D42 layout) |
| `engine/core/src/gfx3d/fades.hpp/.cpp` | new | pure: can a fade bite a sphere; the `{k, c}` pairs |
| `engine/core/src/gfx3d/background.cpp` (in `pass3d.hpp`) | new | pure: the rotation-only, scaled view of a background record |
| `engine/core/src/gfx3d/order.cpp`, `pass3d.hpp` | changed | groups in the order |
| `engine/core/src/gfx3d/screen_pass.cpp` | changed | `prepare()` steps 1–4 |
| `engine/core/src/gfx3d/pass_draws.cpp` | new | the eye's draw loop (moved from `screen_pass.cpp`): groups, batches, depth state, submissions |
| `engine/core/src/gfx3d/submit3d.cpp` | changed | `make_draw` fills `depth` and `fade`; forces a blended material state for an opaque or cut-out draw whose fade is on |
| `engine/core/src/gfx3d/stats3d.cpp`, `gfx3d_init.cpp` | changed | `submissions`, `max_billboards`; billboards freed at shutdown |
| `engine/core/CMakeLists.txt` | changed | the new sources |
| `engine/platforms/shared/raster3d/raster3d.hpp`, `vertex_stage.cpp`, `shade.cpp`, `raster3d.cpp` | changed | a 13th attribute (the fade), alpha × fade, additive blend, depth mode 1 |
| `engine/platforms/3ds/shaders/mesh3d.v.pica` | changed | uniform `fade` after `colorScale`; `outclr.w ×=` the two clamped factors |
| `engine/platforms/3ds/src/video3d_3ds.hpp/.cpp` | changed | the `fade` uniform's location |
| `engine/platforms/3ds/src/mesh_dynamic_3ds.cpp` | new | dynamic meshes: `linearAlloc`, the vertices' address, `GSPGPU_FlushDataCache` on written |
| `engine/platforms/3ds/src/pass3d_3ds.cpp`, `pass_cache3d.hpp` | changed | additive blend, depth state 1 (`C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR)`) in the state cache, the constants run 8 → 12 floats (fade) |
| `engine/platforms/pc/src/video3d_pc.cpp`, `engine/platforms/fake/src/video3d_fake.cpp` | changed | dynamic meshes on the heap (the fake counts writes); depth and fade passed to the rasteriser |
| `tests/gfx3d/test_billboard_geometry.cpp`, `test_billboard_record.cpp`, `test_billboard_batch.cpp`, `test_draw_groups.cpp`, `test_fades.cpp`, `test_background.cpp`, `test_presentation_pixels.cpp`, `test_draw_options_check.cpp` | new | AC-1 – AC-7, AC-12 |
| `tests/mesh/test_make_quad.cpp`, `tests/raster3d/test_raster.cpp` | new / changed | AC-1 (`make_quad`); additive, depth mode, fade in the rasteriser |
| `examples/models/presentation_scene.hpp/.cpp`, `presentation_probes.cpp`, `tests/presentation.nnhs` | new | AC-8, AC-9: the presentation page, its probes, `MODELS_SHOT` |
| `examples/models/bench_scene.cpp` | changed | AC-10 cases: 64 billboards one texture, 64 separate, a full-screen additive quad, the background sphere vs a normal one, the page with everything |

### Data and memory

- `DrawRecord` 88 → 100 B (group in two `flags` bits, `near_fade`, `fade_start`, `fade_end`); part B adds the
  saturation (4 B). For `max_draws_3d = 600` that is 7 KB more.
- Per reserved billboard: `BillboardRecord` 48 B (position, size, rotation, pivot, axis, region as uv, flags) and a
  batch mark (2 B), heap; vertices 4 × 20 B in each of two dynamic meshes and 6 indices × 2 B each (linear on the
  3DS, tag `meshes`). 256 billboards: 12.8 KB heap + 46 KB linear. Accounted in `Stats3D::mesh_bytes`.
- Two dynamic meshes: the 3DS's `C3D_FrameBegin(C3D_FRAME_SYNCDRAW)` waits for the previous frame's GPU work, so one
  would do today; two keep the write safe if that sync changes (D47) and cost 23 KB at 256.
- Time (targets, AC-10; measured 2026-12-08, see gfx3d.md "Costs"): 64 billboards of one texture < 0.5 ms in stereo; the CPU side is one
  corner computation and 4 vertex writes per billboard. With no billboard and no option: one branch per record.

### Platform work

- **pc**: dynamic meshes on the heap; the rasteriser gains the fade attribute, the additive blend and depth mode 1.
  Part B: the fog table read per pixel by view depth; saturation after shading.
- **3ds**: the shader's fade (four instructions); additive and depth state in the pass cache; dynamic meshes in
  linear memory with a cache flush. Part B: the fog unit (`C3D_FogGasMode`, `C3D_FogColor`, `C3D_FogLutBind` with
  the shared table), the pass in W-buffer mode (`C3D_DepthMap`) while fog is on, and combiner stages 3–5 for
  saturation (stage 3 `x·½ + ½` with the lit colour saved to the combiner buffer, stage 4 `DOT3_RGB` with the
  constant `½ + w/2`, stage 5 `INTERPOLATE(buffer, previous, constant alpha = s)`).
- **fake**: the same as pc for pixels (`enable_pixels_3d`); `pass3d_log()` records `Draw3D` with depth and fade; a
  count of dynamic-mesh writes.

### Part B design (D65)

- **Fog.** Core builds a 128-entry table (`fog_table.cpp`, shared like `light_tables.cpp`): entry `i` is the fog
  amount at linear depth `i / 128 × fog_far`, with the 3DS's delta column for interpolation; `fog_far` is the
  camera's far plane. The 3DS binds it to the fog unit and draws a fogged pass in W-buffer mode, so the index is
  linear in depth; the simulator reads the same table at the pixel's interpolated view depth. A material with
  `fog = false` switches the fog unit off for its draws (state cache). Spike (`presentation.nnhs`, page `fog`):
  probes at three distances within ±8 and the reversed depth test still right in W-buffer mode. **Fallback**: a
  per-vertex factor (the shader's view z, like the fades) written as the second texture coordinate, sampling a
  128 × 8 ramp texture on texture unit 1, mixed in combiner stage 3 (`INTERPOLATE(previous, constant fog colour,
  texture 1)`); the simulator then interpolates the factor per vertex too.
- **Saturation.** Reference: `grey = (77 r + 150 g + 29 b) / 256` on the 8-bit lit colour, then
  `out = grey + s × (colour − grey)`, rounded like the combiners (per 8-bit step); the simulator applies it after
  shading, before blending. The 3DS uses stages 3–5 as above (only when `s < 1`, so other draws keep three
  stages). Spike (page `grey`): a blue surface at 0, a texture at 0.5, within ±8. **Fallback**: `DOT3_RGB` on the
  unscaled colour with a −½ bias (two stages; the darkest greys clamp to black), documented if chosen.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1 | `tests/mesh/test_make_quad.cpp`: two triangles, normals +z, the region's uv, pivot at the origin; one-sided culled from behind and two-sided not (fake pixels) (AC-1) |
| FR-2 | `test_billboard_record.cpp`: recorded quad carries region, tint, rotation, pivot; culled outside the view, dropped past `max_draws_3d` and past the reservation, counted; no reservation asserts (AC-1) |
| FR-3 | `test_billboard_geometry.cpp`: for a set of camera rotations the screen-aligned normal is the view axis, axis-locked keeps its axis, degenerate axis falls back; `facing_rotation` gives the same corners for a `make_quad` mesh; per-eye `to_screen` of the centre equals the position's (AC-1) |
| FR-4 | `test_billboard_geometry.cpp`: 16 px through `to_screen` at three distances, perspective and orthographic; its depth that of the position (AC-1) |
| FR-5 | `test_billboard_batch.cpp`: 16 of one material → 1 submission, alternating → 16; runs broken by group or fades; quantised vertices decode within a step (AC-2) |
| FR-6 | `test_presentation_pixels.cpp`: additive red over blue = magenta whichever first; blended red = red; `tests/raster3d/test_raster.cpp`: the clamp (AC-3) |
| FR-7 | `test_presentation_pixels.cpp`: a marker inside a sphere visible as overlay, hidden without; two overlays, the later on top whichever nearer; stereo eye pictures differ by the parallax of its depth; `test_draw_groups.cpp`: order (AC-4) |
| FR-9, FR-10 | `test_fades.cpp`: `{k, c}` values, bite tests on spheres; pixels: a blended streak invisible past its end, a subdivided plane crossing the near range transparent at its near edge and solid at its far edge; an opaque draw with a fade that cannot bite stays in the opaque group (AC-5, part A half) |
| FR-12 | `test_background.cpp`: `to_screen` of a background point unchanged when the camera moves without turning; spheres of radius 1 and 10 000 inside the planes after scaling; per-eye difference = the parallax of infinity; pixels: an object 50 units away, beyond the radius-1 sphere, drawn over it (AC-7) |
| FR-13 | `examples/models` presentation page + `tests/presentation.nnhs` probes in the simulator (PASS) and on the console (PASS, 2026-12-08) (AC-8, AC-9) |
| FR-14 | `test_draw_groups.cpp`: an order without the options equals today's; the models check `A3BF4EDF` and stereo `B3550D40` unchanged; the existing raster golden tests unchanged (AC-8) |
| FR-15 | `test_draw_options_check.cpp`: each invalid value asserts and records nothing; the allocation counter reads 0 over a frame using every option (AC-12) |
| FR-16 | `examples/models` bench cases, `tests/bench.nnhs` lines; the console numbers into `gfx3d.md` "Costs" with the case and date (AC-10, measured 2026-12-08) |
| FR-8, FR-11 (part B) | `test_fog_table.cpp`, pixel tests of AC-5's fog half and AC-6; the spikes' probes on the console |

## Risks and alternatives

- **The blended switch of the near fade** (Q4): a concave mesh in the near range draws without depth writes and may
  show its own far side; a large plane with few vertices fades along its whole length. Mitigation: documented
  (subdivide; convex or cut-out meshes), the console page judges the look. Alternative kept: a dither pattern
  (a cut-out against a screen-space pattern texture), part B if the look fails.
- **Vertex-shader precision**: the PICA200's 24-bit floats make the fade differ from the simulator's by a few
  steps; the tolerance for faded probes is ±6 (proposed, the console run confirms).
- **Background scaling** assumes the mesh surrounds the camera or lies away from it; a mesh through the eye is cut
  by the near plane as any draw is (documented).
- **Dynamic mesh flush**: forgetting the flush shows last frame's quads on the console only; the 3DS specialist
  checks `mesh_dynamic_written` in the console run (the `billboards` page moves every frame).
- **Part B**: the fog unit's index and the W-buffer under the reversed depth test, and the combiner buffer's stage
  rules, are the unknowns; each has a fallback above and the API does not change with the path.
- Rejected: an engine-side 3D particle emitter (non-goal); billboards as instanced geometry (the PICA200 has no
  instancing); a per-screen background mesh (Q7); multiply blending (Q6).

## Stage 0 results

Baseline at `68e5a1a` (2026-12-07): `examples/models` `check.nnhs` PASS (`3d: PASS A3BF4EDF`, `3d pixels: PASS`) and
`stereo.nnhs` PASS (`B3550D40`) in the simulator; the 3DS `models` (3ds-release) `.text` 311 552 bytes; the showcase
kept as `build/logs/040-models-before.png`.

## Stage refinements (built 2026-12-07)

- **Stage 1.** The order's groups come from a per-record byte array (`State3D::groups`, written by `prepare()`), so
  `order_draws` keeps its arrays and takes the groups as an optional last argument (null = spec 026's order). A draw
  record is 100 bytes on a 64-bit PC (the group in two `flags` bits, three fade floats) and the per-draw block grows
  from 116 to 133 bytes (the group byte); the 3D reservation test's bound moved from 128 to 144 bytes per draw. A
  background draw with a fade asserts and records nothing in Release (FR-15's rule for every invalid value), rather
  than being recorded without its fade. `AlphaMode::Add` is accepted by `create_mesh`/primitives and by the
  `.nnhmesh` validator too (the converter never writes it).
- **Stage 2.** The rasteriser's fade multiplies the shaded alpha only when the draw's fade isn't `{0, 1, 0, 1}`, so
  every existing pixel keeps its bytes (the factor is still computed per vertex as a 13th attribute). The near fade's
  bite test uses the sphere's nearest depth (`depth − radius < near + near_fade`), the far one its farthest (`depth +
  radius > fade_start`). The 3DS shader's fade is seven instructions (the two pairs in `.xy` lanes), not four; the
  depth mode is part of the pass's blend state (`PassState::depth`), not of `PassCache3D`, whose constants run is 12
  floats (`kPassConstants`).
- **Stage 3.** `region_uv` lives in `billboard_geometry.cpp` and `make_quad` (in the mesh module) uses it, so the
  quad and the billboard read a region the same way. `facing_rotation` ignores its `position` (every billboard faces
  the camera's orientation); Axis facing falls back to Screen facing when `|axis × back|² ≤ 10⁻⁶`.
- **Stage 4.** The reservation is in its own file, `billboard_reserve.cpp` (records and runs in one heap block, the
  two dynamic meshes, replaced meshes retired until the next GPU wait like released meshes: `State3D::retired`,
  `billboards_after_frame`/`billboards_gpu_idle` on the 3D hook); the quads are written by `billboard_write.cpp`.
  Measured: 104 heap bytes per reserved billboard (`BillboardRecord` 76 + `BatchRun` 28 on a 64-bit PC) and 184
  linear (two × 4 × 20 B of vertices + two × 6 × 2 B of indices); 256 billboards ≈ 26 KB heap + 46 KB linear. A batch
  is marked over the order as the pass draws it (the run list sits in the free sort scratch); a mesh draw between two
  billboards ends a run, a background billboard is always alone (its own scaled view). A run's fade pairs come from its
  settings whether or not they bite (`billboard_run_fades`: a pair that can't bite is 1 there). The billboard's
  texture coordinates are quantised over 0..1 with a fixed decode. `AlphaMode::Add` in a `.nnhmesh` passes the
  validator (`create_mesh` validates its built bytes), so the validator test's refused alpha mode is now 4.
- **Stage 5.** The page is a scene of its own, `PresentationScene` (UP in the showcase, `MODELS_DEMO=presentation`
  or `MODELS_SHOT=<page>`), in `presentation_scene.cpp` (controls, the check), `presentation_pages.cpp` (the five
  pages), `presentation_probes.cpp` (probes and their formula colours) and `presentation_self_check.cpp` (2 000
  seeded cameras through `facing_rotation` and per-eye `to_screen`, golden `02D1A0A8`, also a unit test). The bench
  cases are the page's own (`presentation_bench.cpp`, `tests/presentation_bench.nnhs`, Y on the page), not new cases
  of spec 026's `bench_scene.cpp`, so that bench's flow and budgets stay as they are; nothing is judged until the
  console sets budgets. The page's screenshots' hashes are in `tests/golden.txt`.
- **Stage 7.** The [review](../../docs/reviews/2026-12-07-spec-040.md) (approve with fixes) moved `region_uv` to the
  mesh module (`mesh/region_uv.cpp`), made a failed reservation free only what it made, ends a batch where its
  billboards spread over more than 256 × its smallest quad (`RunExtent`: the quantisation step stays under 1/256 of a
  quad), and sends no fade with an opaque billboard run. Left for later: a draw wholly past its fade's end is still
  submitted (the bench measures the fill first) and the debug boxes skip billboards and misplace a background mesh's.

## Part A results

Built 2026-12-07 on the PC, reviewed and checked on Linux; the console checks (stage 8) ran on 2026-12-08 (below the list):

- **Tests.** 80 new unit tests (options and their checks, groups and the order, fades, the background view, the
  rasteriser's additive/depth/fade, the pass, fake-platform pixels in mono and stereo, `make_quad`, the billboard
  geometry, records, reservation (with D47's retirement), batches and their edge cases, billboard pixels, no
  allocation over a stereo frame using every option, the presentation self-check) and a conformance case for dynamic
  meshes. Mutation checks: dropping the fading draw's blended switch fails 2 tests, never joining a run fails 2.
  `ctest --preset pc-debug`: 416/416 passed (one test disabled before this spec); `pc-release`: 365/365.
- **Goldens unchanged**: the models self-check `A3BF4EDF`, stereo `B3550D40`, the showcase/check/smoke screenshot
  hashes (headless). The window renderer's showcase PNG (`4246bf3b…`) differs from the headless one; the 3D pixels are
  the CPU rasteriser's in every mode, so this is the window's 2D path, not checked against the base build.
- **Example.** `presentation.nnhs` PASS (self-check `02D1A0A8`, probes mono and stereo, five pages);
  `presentation_bench.nnhs` PASS in the simulator (64 billboards of one texture: 1 submission; 64 quads: 64).
- **Size.** 3ds-release `hello` `.text` 202 116 bytes, unchanged (a 2D game links none of it); `models` 311 552 →
  343 020 (the 3D additions and the page). 3ds-release and 3ds-dev build without a warning; `check_release_strings.sh`
  clean on the `.3dsx` files. Memory: 104 B heap + 184 B linear per reserved billboard; draw records 100 B.
- **Linux (`final`)**: GCC 14 4 445 tests and the 32-bit host 4 445 tests, 0 failures; the consumer, `nnh new` and
  release checks passed. It found two problems, both fixed: GCC 13 refused `set_lighting(screen, {})` in the example,
  and ASan a pass-cache test still passing an 8-float array to the 12-float constants run. The fixes were re-checked
  with `fast`: GCC 13 and ASan/UBSan 4 450 tests, 0 failures; on Linux `presentation.nnhs`, `check.nnhs` and
  `stereo.nnhs` PASS (`02D1A0A8`) and the five pages' screenshots have the Windows hashes byte for byte.

## Stage 8 refinements (the part B spikes, built 2026-12-11 on branch `spike/040-fog-grey`, console run passed 2026-12-11: fog=PASS, grey=PASS with mask `0x4`)

- **Wiring.** Not an API and not for main as is (the code stays on the branch; main has only these notes and the results): the CMake option `NNH_SPIKE_040` (ON on the branch) adds the 3DS
  extension `<nnh/3ds/spike040.hpp>` and `spike040_3ds.cpp`, whose three hooks in `pass3d_3ds.cpp` (after the lights in
  `begin_3d`, after `combiners()`, before `end_3d` restores citro3d's defaults) do nothing until a setter is called, so
  every other page, golden and self-check is unchanged. `examples/models` gains a spike page (A in the showcase,
  `MODELS_DEMO=fog-spike|grey-spike`; `spike_scene.*`, `spike_pages.cpp`) reaching the hooks through
  `spike_backend.hpp` (`spike_backend_3ds.cpp`, else `spike_backend_none.cpp`), and the pure `spike_math.*` (the
  shared table, the fog unit's index and lookup, the grey reference and a combiner model; 10 unit tests). The script
  is `tests/spikes.nnhs` (its own file: `presentation.nnhs` stays part A's check): screenshots of both pages first, then
  X runs every probe round and logs one line per probe and `spikes: verdict PASS|FAIL fog=… grey=…`.
- **Fog (T8.4).** The table's entry `i` sits at view depth `near + i/128·(far − near)` (not `i/128·far`: the W-buffer
  depth starts at the near plane). The pass's depth map is `C3D_DepthMap(false, −1/near, 0)`, near read from core's
  projection (`P[14]/(P[10] − 1)`): depth `(far − d)/(far − near)`, so the reversed `GREATER` test and the 0 clear
  still hold, and with z-flip the index is `(d − near)/(far − near)·128`. Page: camera at the origin, near 0.5, far 50,
  fog 8..40 towards (190, 200, 220); unlit camera-facing quads (one depth per quad). Expected probe colours (Azahar's
  fog model, ±8; printed by the PC run too): red (230, 50, 50) at 4 → (229, 50, 50); green (40, 200, 60) at 24 →
  (114, 200, 139); blue (50, 80, 230) at 46 → (190, 200, 220); white (235, 235, 235) at 12 over magenta at 30, drawn
  first (pair A) and last (pair B) → (229, 230, 233) both; pair A's magenta part (220, 40, 200) at 30 →
  (199, 149, 213). A Z-buffer round
  follows as a diagnostic only (the default depth crowds every probe past index 115). The simulator has no fog unit:
  its page draws these colours (the reference picture), so the PC run checks the probes' places and the arithmetic.
- **Grey (T8.5).** Stages 3–5 as the plan's platform work says, with the buffer update mask `0x4` (stage 2's lit
  colour; Azahar latches a stage's write for the stage after next, so stage 5 reads stage 2's output). Page: a lit
  blue quad and a lit, textured (checker × orange), specular quad; the expected colours come from the console itself:
  grey off gives each probe's lit colour, grey 255 must give it back ±2 (the buffer rule; on a miss mask `0x2` is
  tried and named in the log), grey 0 and 128 must give the plan's reference ±8 (`(77 r + 150 g + 29 b)/256`, then
  `grey + s·(c − grey)`; Azahar's integer combiner model stays within 3 of it over the whole colour cube, printed
  beside each probe). The simulator skips these rounds ("spike: 3DS only"): its saturation is part B.
- **What the result picks.** `fog=PASS`: part B builds D65's fog unit with the shared table and the W-buffer pass
  (T9.1/T9.2 as planned). `fog=FAIL` with the Z-buffer diagnostic matching: the unit works but W-buffer depth does not
  map as derived; reconsider the depth map before the fallback. `fog=FAIL` otherwise: the fallback (a per-vertex
  factor sampling a ramp on texture unit 1, combiner stage 3). `grey=PASS`: the three stages (mask as logged) for
  T9.3. `grey=FAIL` at 255 with both masks: the buffer rule is unknown, use the two-stage fallback (`DOT3_RGB` on the
  unscaled colour with a −½ bias); `FAIL` only at 0/128: compare the printed combiner model with the console's values
  before choosing the fallback.

## Stage 9 refinements (part B, built 2026-12-11 on branch `feat/040-part-b`)

- **`Draw3D::saturation` is a byte** (`round(s · 255)`, 255 = unchanged), not a float: the combiner's constant and
  the rasteriser's mix both work in bytes, and the record stays 104 B. `DrawOptions3D::saturation` stays a float
  (−1 = the screen's).
- **`Pass3D` carries the fog's range and the camera's planes** (`fog`, `fog_color`, `fog_start`, `fog_end`,
  `fog_near`, `fog_far`), not a table: each backend keeps a `raster3d::FogTable` and rebuilds it only when the range
  changes (the 3DS from the same `fog_table.cpp`, so both read the same numbers). The 3DS builds its depth map from
  the pass's projection (`near = P[14] / (P[10] − 1)`) and restores citro3d's defaults before citro2d draws.
- **The rasteriser's saturation is the plan's reference** (`grey = (77r + 150g + 29b + 128) / 256`, then
  `(grey · (255 − s) + c · s + 127) / 255`), not a model of the combiner: the console's combiners came within 2 of it in
  the spike, inside AC-6's tolerance. The fog's mix truncates like the fog unit (the console read 230 where the model
  gives 229 for the red probe, 199 for 200: within ±3).
- **Order in the rasteriser**: shading → bytes, the cut-out (alpha) test first, then saturation → fog → blend; with
  both off the bytes are those of part A (every golden unchanged).
- **The fog's near plane is the eye's** (review of 2026-12-11, item 1): `EyeView::near_plane` (the camera's, or
  spec 041's comfort depth when `max_pop_out` moves each eye's near plane) goes into `Pass3D::fog_near`, so the
  3DS's W-buffer depth map, which follows the projection, and the table agree.
- **The example's probes**: part B's pages probe themselves in the presentation check (`presentation probes fog:
  PASS`, `... grey: PASS`); `kMaxPresentationProbes` 6 → 8. The bench has 10 cases (the four new ones: `fog page
  without fog`, `fog full screen`, `saturation every draw`, `fog and grey pages`); its `pages` case still cycles part
  A's five pages, so part A's measured numbers stay comparable. After the first console run (2026-12-11: the stereo
  `fog and grey pages` case missed 293/600), three cases were appended — `grey page`, `fog page`, `fog and grey pages
  every 30 frames` — and every line ends with the GPU's busy time (`profile::frame_parts()`), to tell a page over the
  frame from a cost of swapping pages; no per-swap cost was found in the backend (the fog table is made only when its
  range changes; binding it re-sends its 128 words on every fogged pass, the same in the fog-only cases).

## Part B (built; later work)

Fog (FR-8) and saturation (FR-11) are stage 9 above. Also later, if a game asks: a 3D emitter on batched billboards; a dither near fade; multiply blending.

## Constitution Check (after design)

Unchanged from the check before design. The design added a contract area (dynamic meshes) that only core's 3D
module calls, so XI holds: a 2D game links none of it. The billboard capacity as a call keeps XII's "no stable header
changes". Part B adds no include and stays in the same headers.
