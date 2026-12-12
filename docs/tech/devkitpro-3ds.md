# devkitPro and the Nintendo 3DS

The 3DS backend (`engine/platforms/3ds/`) is built with devkitPro's open toolchain. Headers are in
`C:\devkitPro\libctru\include` (Linux/macOS: `/opt/devkitpro/libctru/include`); read them when in doubt.

## Pieces

| Library / tool | Role | Header |
|----------------|------|--------|
| devkitARM | GCC cross compiler for the ARM11 (`armv6k`, hard float) | — |
| libctru | System services: GPU memory, HID (input), APT (app lifecycle), filesystem, romfs, ndsp (audio), sockets | `<3ds.h>` |
| citro3d | GPU (PICA200) API: render targets, textures, shaders, frames | `<citro3d.h>` |
| citro2d | 2D on top of citro3d: sprites, shapes, text, sprite sheets | `<citro2d.h>` |
| tex3ds | Converts PNG → GPU texture/atlas `.t3x` (pre-tiled) | tool |
| picasso | Assembles PICA200 vertex shaders → `.shbin` | tool |
| 3dsxtool / smdhtool | ELF → `.3dsx`; title/icon metadata `.smdh` | tools |
| 3dslink | Sends a `.3dsx` to the Homebrew Launcher netloader | tool |

## App lifecycle (what our backend does)

```cpp
gfxInitDefault();                       // framebuffers
C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);      // GPU command buffer (0x40000)
C2D_Init(max_draws + max_tiles + 4096 + 256); // 2D objects per frame: draws + tile quads + debug glyphs + overlay
C2D_Prepare();
top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
while (aptMainLoop()) {                 // false when the user closes the app from the HOME Menu
    hidScanInput();                     // once per frame, then hidKeysHeld/Down/Up
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(top, color); C2D_SceneBegin(top);
    /* draw */
    C3D_FrameEnd(0);                    // submits; the GPU draws on, the next FrameBegin waits (vsync, 60 Hz)
}
C2D_Fini(); C3D_Fini(); gfxExit();      // reverse order
```

Always leave through `aptMainLoop()` returning false or the game's own exit; never `exit()` mid-frame.

## Hardware limits (design for Old 3DS)

| Resource | Limit | Consequence |
|----------|-------|-------------|
| CPU | ARM11 MPCore 268 MHz (New 3DS: 804 MHz) | No per-object virtual calls in hot loops; batch work |
| RAM for apps | ~64 MB on Old 3DS in the default mode (more on New 3DS) | Budget assets; stream music |
| Linear heap | 32 MB by default on Old 3DS; rest is the normal heap (`malloc`) | GPU buffers and textures must be in linear memory or VRAM |
| VRAM | 6 MB, two 3 MB banks; allocations don't cross banks | Render targets (including the screens) live here |
| Textures | Width and height each a power of two, 8 to 1024 | Pad or atlas images; the build checks it (`IMAGES` and `ASSETS`) |
| Screens | Top 400×240 (stereo 3D), bottom 320×240 (touch) | Framebuffers are rotated in memory; citro2d handles it |

- The CPU **cannot write VRAM** directly; upload with the GPU (citro3d does it).
- Memory split can be changed by defining `__ctru_heap_size` / `__ctru_linear_heap_size`
  (see `<3ds/env.h>`); measure before changing it. `osGetMemRegionFree()` reports free memory.
- `APT_CheckNew3DS(&is_new)` tells the model at runtime. New 3DS extra memory/CPU modes need a `.cia`
  with the right `.rsf` settings.
- **Float compares are expensive in hot loops.** The VFPv2 has no compare-to-register: every `if (a < b)` on floats is
  `vcmp` + `vmrs` + a branch, and `vmrs` stalls the ARM pipeline until the VFP result is ready (adds take 8 cycles).
  A loop over many items should reject them with integer tests where it can (spec 019's box scans compare floats'
  bit patterns as integers and test finiteness on the bits: 88 instructions with 10 float compares became 11–17
  integer instructions per rejected box, see
  [plan 019](../../specs/019-collision-layers-and-queries/plan.md#console-bench-refinement)). Check the disassembly
  (`arm-none-eabi-objdump -dr` of a `3ds-dev` object) for `vmrs`, `memset`/`memcpy` calls, `__aeabi_*` helpers
  (64-bit conversions, divisions: the ARM11 has no integer divide) and `floorf`/`ceilf` calls (VFPv2 can't round).
- **Code placement.** A tight loop's Old 3DS time depends on where the linker puts it, not only on its instructions.
  The pathfinding bench's `sync` (spec 025) measured 3.84 ms, then 4.00, then 4.77–4.87 ms across merges that never
  touched it: the disassembly of `sync_span` and `grid_cell_masked` was identical, only their addresses moved (by 88
  bytes in the last step, from a change to the remote session). Aligning both to a 32-byte cache line
  (`__attribute__((aligned(32)))`, `map_sync.cpp`, `map_filtered_grid.cpp`) brought it back to 3.86 ms
  (1.0.0-rc.1, 2026-12-12). When a console bench moves with no change to its code, compare the hot symbols'
  addresses (`arm-none-eabi-nm -C` of the `.elf`) before looking for a cause in the code; align the hot functions
  (and keep a file-local one out of line with `noinline`, or the alignment has nothing to apply to) rather than raising
  the budget. Whether the cost is cache misses or fetch and branch-prediction effects was not measured.

## 2D drawing (what our backend does)

Spec 004, [rendering.md](../architecture/rendering.md). Files: `texture_3ds.cpp`, `draw2d_3ds.cpp`,
`draw_tiles_3ds.cpp` (spec 012).

- **Textures**: the build converts each PNG with `tex3ds -f rgba8888 -z auto` into a `.t3x` embedded
  in the executable; `Tex3DS_TextureImport(data, size, &tex, nullptr, false)` decompresses it into a
  `C3D_Tex` in **linear** memory (`false` = not VRAM). Nearest filter, clamp to edge. The handle owns
  the `C3D_Tex` and the `Tex3DS_Texture` (freed with `C3D_TexDelete` + `Tex3DS_TextureFree`). Core
  accounts `tex.size` bytes under the `textures` tag.
- **Regions**: one `Tex3DS_SubTexture` per draw. citro3d textures are stored bottom-up, so
  `top = 1 - y/H` and `bottom = 1 - (y+h)/H` (top > bottom; top < bottom would mean "rotated" to tex3ds).
- **Sprites**: `C2D_DrawImage` with `C2D_DrawParams`: `pos.x/y` is where `center` (the pivot) lands,
  `pos.w/h` the size — negative to flip inside the rectangle, like SDL — and `angle` in radians.
  Tint/opacity: `C2D_SetTintMode(C2D_TintMult)` and `C2D_PlainImageTint(color, 1.0)`; white opaque
  draws pass no tint. The mode is set back to `C2D_TintSolid` after the pass (debug text).
- **Shapes**: `C2D_DrawRectSolid`; outlines as four 1-pixel rectangles inside the rectangle; lines with
  `C2D_DrawLine` through pixel centers, 1 pixel thick.
- **Capacity**: citro2d's object buffer is sized at `C2D_Init` from `AppConfig::gfx.max_draws` plus
  `AppConfig::gfx.max_tiles` (core never sends more tile quads per frame) plus the debug pass (core's 4096
  debug glyphs and overlay rectangles); an outline costs 4 objects. Each object reserves about 192 bytes of
  `Linear` memory (6 vertices).
- **Tiles** (`draw_tiles_3ds.cpp`, spec 012, D26): one `C2D_DrawImage` per quad with angle 0 and no pivot;
  `1/width` and `1/height` of the texture are computed once per batch and one `C2D_ImageTint` is shared
  (none when the batch is white and opaque). Mirrors are a negative `pos.w`/`pos.h`, as for sprites (citro2d
  swaps the corner texcoords). Tiled's **diagonal flip** uses tex3ds' rotated sub-texture rule: when
  `top < bottom`, a corner reads `(u, v) = (top|bottom, left|right)`, so `left = v` of the tile's top row,
  `right = v` of its bottom row, `top = u` of its left column and `bottom = u` of its right column shows the
  tile transposed; the mirrors then apply to that, as Tiled does. **Confirmed on an Old 3DS XL** (spec 012
  T3.9, 2026-11-21): `examples/platformer`'s flip test shows all 8 orientations as the PC screenshot (the PC
  side is verified pixel by pixel), with no seams under a scrolling camera. **Zoom** (spec 018, D33): each quad
  is drawn `dst_w` (+1 with `kTileOrientWiden`) by `dst_h` (+1 with `kTileOrientTaller`) with the same texture
  coordinates (the source is still the `tile_w × tile_h` square; the diagonal flip's transposed texcoords work for a
  non-square destination); `GPU_NEAREST` makes integer zooms exact texel squares. Texel bleeding at fractional
  zooms (the PICA200's limited texcoord precision) is checked by the console screenshots of
  `examples/camera/tests/check.nnhs` (zoom 1.5 and 0.5; pending); if it shows, the plan's mitigation insets the
  source by 1/256 texel only when the destination isn't the tile size.
- **Tile cost** (Old 3DS XL, Development build, `examples/platformer`'s bench, `tests/gate.nnhs`): 4 full
  layers of 16×16 tiles on the top screen + 300 sprites run at avg 16.7 ms, worst 17.4 ms, 0 missed frames of
  600; the limits at 60 Hz are **6 layers** with 300 sprites and **600 sprites** with 4 layers. No fallback of
  decision D26 (a tighter vertex loop, pre-rendered chunks) was needed.
- **Textures from pixels** (`texture_create_rgba`, used for the built-in font): `C3D_TexInit(w, h,
  GPU_RGBA8)` in linear memory, then the CPU writes the GPU layout itself: 8×8 tiles left to right, rows
  of tiles from the **top** of the image, Morton (Z) order inside a tile with rows top-down too, each
  pixel a `u32` `0xRRGGBBAA`; then `C3D_TexFlush`. **No vertical flip** — measured on an Old 3DS XL
  with four variants of the font (flipping tiles and/or rows gave scrambled or upside-down glyphs). The
  font is a good test pattern: each glyph is exactly one tile. No citro2d text (`C2D_TextBuf`): all text
  is engine sprites.
- **Changing pixels** (spec 039, `texture_update_3ds.cpp`): the same layout written in place for a rectangle of an
  RGBA8 or LA4 texture (`0xF0 | coverage / 17`), then `GSPGPU_FlushDataCache` of the rows of tiles touched (one
  contiguous run); `texture_read_alpha` reads the LA4 nibble back × 17. Core calls it only when the GPU draws no
  submitted frame (D69). Its cost per pixel and the flush's are measured by `examples/pixels` `bench.nnhs` (Old 3DS XL, 2026-12-08: 94.1 ns a pixel,
  [texture-pixels.md](../api/texture-pixels.md)).

## 3D drawing (spec 026, what our backend does)

> Status: built and linked (026a, mono); the first console run (the smoke and check scripts of `examples/models`)
> confirms the open points below.

- **Only with 3D on** (`AppConfig::gfx.max_draws_3d > 0`): `C3D_Init` gets 640 bytes of command buffer per 3D draw
  more; `video3d_init` replaces citro2d's top target (RGBA8 + 16-bit depth) by `C3D_RenderTargetCreate(240, 400,
  GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8)` on the same output (`C3D_RenderTargetSetOutput(…, GFX_TOP, GFX_LEFT, …)`,
  transfer flags as citro2d's). VRAM: the depth buffer grows from 192 000 to 384 000 bytes. A 2D game keeps
  citro2d's targets untouched.
- **2D in a 3D game** draws with the depth test off and colour writes only (`C3D_DepthTest(false, GPU_ALWAYS,
  GPU_WRITE_COLOR)` after every `C2D_Prepare()`), so 2D below the world never hides it; the frame-start
  `C2D_TargetClear` clears the depth to 0.
- **The pass** (`pass3d_3ds.cpp`): `C2D_Flush()`, bind the mesh shader, depth test `GPU_GREATER` with writes (blended
  draws: colour writes only), the light environment; per draw: the model-view (3×4, the quantisation decode folded in)
  and normal matrices, then — each only when it changes in the pass (`pass_cache3d.hpp`; citro3d itself resends what it
  is given: a vertex buffer costs 40 command words on every `C3D_GetBufInfo`, a `C3D_TexBind` clears the GPU's texture
  cache) — the uv decode and colour scale (base × tint / 255), the attribute layout and vertex buffer of the mesh's
  vertex format (12/16/20 bytes; missing texture coordinates and colours are fixed attributes, sent with every layout
  change: see below),
  texture filter, wrap and binding, combiners, culling, alpha test or blending, then `C3D_DrawElements(GPU_TRIANGLES,
  n, C3D_UNSIGNED_SHORT, …)` from linear memory: 58–66 command words for a run of draws of one mesh (plan 026,
  "Optimisation round"). At the end: touched textures' parameters restored, lighting unbound, alpha test and culling
  off, every combiner reset, `C2D_Prepare()`, the blending and the 2D depth state (`ctr::restore_2d_state`).
- **citro2d never sets the blending**: neither `C2D_Init` nor `C2D_Prepare` calls `C3D_AlphaBlend`; it relies on
  `C3D_Init`'s default (`GPU_BLEND_ADD`, `GPU_SRC_ALPHA`, `GPU_ONE_MINUS_SRC_ALPHA` for colour and alpha). The pass
  sets `GPU_ONE`/`GPU_ZERO` for opaque and cut-out materials, so `restore_2d_state` sets the default again: without it,
  a pass whose last draw was opaque left every later 2D draw of both screens unblended until the next pass (text glyph
  cells drawn as solid blocks; found on the Old 3DS, guarded by the models check's `2d-after-opaque` probe scenes).
  Any new GPU state a 3D (or other raw citro3d) pass changes must be put back the same way.
- **Fixed attributes live in attribute slots, and loaders overwrite them**: `C3D_FixedAttribSet(id, …)` takes the
  attribute's place in the `C3D_AttrInfo` (loaders first, in the order added, then the fixed ones), not the shader's
  input register. When a later layout makes that slot a loader, the PICA200 loses the fixed value: a layout with uv and
  colour (four loaders) drawn between two layouts without colour left the second one reading garbage as its colour
  (dark, blotchy meshes; FB-053, found on the Old 3DS). The pass therefore sends the fixed values again at every layout
  change, at the slots `ctr::fixed_attribute_slots()` derives from `layout()`'s order (`pass_cache3d.hpp`, tested on
  the PC). `layout()` compares the slots `AttrInfo_AddFixed` returns with that function and fails `video3d_init` if
  they differ; the models check's `layouts` probe scene draws all four layouts (1 3 1 2 3 0 1) in one pass.
- **Vertex buffer padding**: the components given to `BufInfo_Add` must fill the stride. A mesh with colours drawn
  with `vertex_colors = false` reads 4 bytes less than its vertex holds; with only the loaders named, the Old 3DS drew
  nothing for it. The pass adds a padding component (`0xC` = 4 bytes … `0xF` = 16) for the skipped bytes:
  `ctr::vertex_buffer_layout()` (`pass_cache3d.hpp`, tested on the PC). The `layouts` probe checks both padded cases on
  the console: layout 0 (12 of 16 bytes) and the last layout 1 (16 of 20).
- **Frame timing**: `C3D_FrameBegin(C3D_FRAME_SYNCDRAW)` (at the start of `nnh::frame()`) waits for the previous
  frame's GPU work and the GPU starts on a frame's commands only in `C3D_FrameEnd`, so a frame's CPU and GPU times add
  up; citro3d's `C3D_UpdateUniforms` scans all 96 float registers of the vertex and the geometry shader at every draw.
  Measured on the Old 3DS XL (console run 2): ≈ 110 µs of frame time per small 3D draw, ≈ 63 µs of it the GPU's.
  Overlapping them (the wait moved to the end of the frame) was measured and dropped: the ARM11 ran 45–50 % slower
  while the GPU worked (plan 026). Because `C3D_FrameEnd` returns with the GPU still drawing, core frees released
  textures and meshes only after the next `C3D_FrameBegin` (D47); `platform::finish_frames()` enters citro3d's next
  frame early (`C3D_FrameBegin(0)`, no public wait otherwise) and `shutdown()` closes it with `C3D_FrameEnd(0)`.
- **Shader** `engine/platforms/3ds/shaders/mesh3d.v.pica`, built by `picasso` through `ctr_add_shader_library` and
  embedded by `dkp_add_embedded_binary_library` (`nnh_mesh3d_shader_shbin.h`): raw int16 positions × model-view,
  int8 normals × normal matrix → the normal quaternion (citro3d's `fragment_light` method), the view vector, uv × scale
  + offset, colour × colour scale. Uniforms are always the instruction's first source (picasso refuses a uniform in
  the second one).
- **Projection**: core gives an OpenGL clip-space projection; `tilt3d_3ds.cpp` multiplies it by a constant matrix taken
  once from citro3d itself (`Mtx_PerspTilt(ref) × inverse(GL(ref))`): the PICA's depth range and the 90° screen
  rotation. A Development self-test compares the result with `Mtx_PerspTilt` and `Mtx_OrthoTilt` for other parameters
  and logs `3d tilt: PASS|FAIL` after the first frame.
- **Lighting** (`lights3d_3ds.cpp`): one `C3D_LightEnv`, 4 `C3D_Light`s (position w = 0 directional, 1 point), material
  ambient and diffuse 1 and specular 0 = the draw's specular colour; `D0` on N·H with a signed input, one table per
  shininess level (8 × 1 KB, filled from `engine/platforms/shared/raster3d/light_tables.cpp`, the simulator's tables),
  `C3D_LightEnvClampHighlights(true)`; point lights' distance attenuation through a `C3D_LightLutDA` with scale
  1/range and the shared (1 − x)² table. Combiners: `TEXTURE0 × PRIMARY` (or `PRIMARY`), then `× FRAGMENT_PRIMARY`,
  then `+ FRAGMENT_SECONDARY` (lit only).
- **Texture orientation**: the engine's v is 0 at an image's top (glTF); citro3d samples v = 1 there, so
  `pass3d_3ds.cpp` sends the shader's uv decode as `(scale.u, −scale.v, offset.u, 1 − offset.v)` (v' = 1 − v), as the
  2D subtextures do with `1 − y/H`. Confirmed by the probe check on the Old 3DS (spec 026, console run 3).
- **Stereo** (026b): `video3d_init` also makes the right eye's target (RGBA8 + D24S8,
  768 000 B of VRAM: 1.5 MB with the left one) on `GFX_TOP, GFX_RIGHT` with the same transfer flags. `eyes_3ds.cpp`:
  `set_stereo(on)` calls `gfxSet3D` only when the frame's eye count changes; `select_eye` swaps `ctx.targets[0]` between
  the two targets, so citro2d and the 3D pass draw on the selected eye, and clears the right one with `C2D_TargetClear`
  (colour, depth 0) at its first selection in a frame — it flushes and splits the frame first, so the clear is ordered
  after what came before. citro3d copies a target to its framebuffer only in frames that drew on it, so a mono frame
  leaves the right target alone. The slider is `osGet3DSliderState()` (`slider_3ds.cpp`, shared memory: no service
  call); the console model is read once (`system_3ds.cpp`), since core asks for the capabilities every frame with 3D
  on. `remote_capture_right` reads the right target after a stereo frame (else the top one) with the same marker wait.
  Checked on the Old 3DS XL (spec 026, plan "Stage 13 results"): the off-axis projection (`P[0][2] ≠ 0`), the right
  eye's clear and depth and `gfxSet3D` with the slider moving all pass; two eyes cost about 1.8 times one in the
  draw-bound case.
- **Presentation (spec 040 part A, D64; console checks passed 2026-12-08)**: the mesh shader has a fourth per-draw uniform,
  `fade` (two `{k, c}` pairs after `colorScale`): the vertex colour's alpha × `clamp01(z·k₀ + c₀) × clamp01(z·k₁ + c₁)`
  of the view z (seven instructions; `{0, 1, 0, 1}` multiplies by exactly 1), so the pass cache's constants run is 12
  floats (`kPassConstants`). Blending gains additive (`SRC_ALPHA, ONE` for colour, the destination alpha kept) and the
  pass's blend state gains the depth mode: `Draw3D::depth = 1` (background and overlay draws) is
  `C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR)`. Billboards are drawn from **dynamic meshes**
  (`mesh_dynamic_3ds.cpp`): 20-byte vertices and fixed indices in linear memory; core writes a frame's quads before the
  first `begin_3d` and `mesh_dynamic_written` flushes them from the data cache (`GSPGPU_FlushDataCache`); two meshes
  alternate by frame, so one is never written while the GPU may read it. A missing flush would show last frame's quads
  on the console only: the `billboards` page moves every frame to show it.
- **Fog and grey, proved on the console for spec 040 part B (T8.4/T8.5, 2026-12-11)**, built into the backend by part B
  (`fog_grey_3ds.cpp`, called from `pass3d_3ds.cpp`: the fog unit only in a fogged pass, switched off per draw for a
  material with `fog = false`; stages 3–5 only while a draw's saturation is under 255, stage 5's constant alone when
  only the level changes; the table is `engine/platforms/shared/raster3d/fog_table.cpp`, the rasteriser's own). Fog: `FogLut_FromArray` of a table core-side code computes, `C3D_FogGasMode(GPU_FOG,
  GPU_PLAIN_DENSITY, true)` (z-flip), `C3D_FogColor` (`0x00BBGGRR`), `C3D_FogLutBind`, and the pass in W-buffer mode
  `C3D_DepthMap(false, −1/near, 0)`: the engine's PICA projection gives `z = −near·(far − d)/(far − near)`, so the depth
  is `(far − d)/(far − near)` (linear, 1 at the near plane: the reversed `GREATER` test and the 0 clear hold) and the fog
  index `(1 − depth)·128` is linear in `d`; every probe came within 1 of the expected colour, while the default Z-buffer
  depth puts every probe past the table's end. Grey: stage 3 `MULTIPLY_ADD(previous, 128, 128)`, stage 4 `DOT3_RGB`
  with the constant `(166, 202, 142)` (weights 77/149/29 of 255), stage 5 `INTERPOLATE(PREVIOUS_BUFFER, PREVIOUS,
  constant alpha = s)` with `C3D_TexEnvBufUpdate(C3D_RGB, 0x4)`: a stage's buffer write is read two stages later, so
  mask `0x4` keeps stage 2's lit colour (exact at s = 255, within 2 of the reference at 0 and 128). Put back citro3d's
  defaults (no fog, `C3D_DepthMap(true, −1, 0)`, no buffer updates) before citro2d draws.
- **Never delete a render target inside citro3d's frame**: `C3D_RenderTargetDelete` there is a `svcBreak` (the console
  freezes). At exit core has already waited for the GPU through `finish_frames`, which leaves citro3d inside an empty
  frame, so `video3d_shutdown` deletes no target: `C3D_Fini` frees them all after `shutdown()` closes that frame.

## Input (HID)

`hidScanInput()` once per frame, then `hidKeysHeld()`, `hidKeysDown()`, `hidKeysUp()` (`KEY_A`, `KEY_DUP`...),
`hidTouchRead(&touch)` for the bottom screen, `hidCircleRead(&circle)` for the Circle Pad. ZL/ZR and the
C-Stick exist only on New 3DS models.

What our backend (`input_3ds.cpp`) does:

- Buttons from the D-Pad keys only (`KEY_DUP`...); `KEY_UP` would also include the Circle Pad, which the
  engine keeps separate (the game can opt into a mirror, see [api/input.md](../api/input.md)).
- Touch: `KEY_TOUCH` in `hidKeysHeld()` says whether the screen is touched; `hidTouchRead` gives the point
  (`px` 0–319, `py` 0–239).
- Circle Pad: `circlePosition.dx/dy`, y up, divided by 156. Measured on an Old 3DS XL: 159–167 at full
  push depending on the direction, so 156 reaches full deflection everywhere; core clamps the rest.
- C-Stick: needs the **IRRST** service. `init()` calls `irrstInit()` only when `APT_CheckNew3DS` says New
  3DS (`irrstExit()` at shutdown); each frame `irrstScanInput()` then `hidCstickRead`. If it fails to
  start, the C-Stick reads 0 and the game still runs. Its range (156) is not measured yet.

## Files, romfs, audio

- `romfsInit()` mounts the assets packed into the `.3dsx` as `romfs:/`. `sdmc:/` is the SD card.
  Our backend (`assets_3ds.cpp`, spec 007): `assets_mount()` = `romfsInit()` (a `.3dsx` without romfs
  fails it: the game has no assets), reads with `fopen("romfs:/<path>")`, `romfsExit()` at shutdown. The
  build packs `build/<preset>/<game dir>/assets/` with `ctr_create_3dsx(... ROMFS <game>_assets)`; romfs
  paths are case-sensitive, which core enforces on every system. Files are read from the SD card on
  demand, not loaded with the program.
- Audio uses `ndspInit()`, which needs the DSP firmware dumped once on the console
  (`sdmc:/3ds/dspfirm.cdc`, e.g. with the DSP1 homebrew); without it `ndspInit()` fails. Our backend
  (`audio_3ds.cpp`, spec 008, decision D21): the DSP mixes 24 channels in hardware; voices use channels
  0–21 (one `ndspWaveBuf` each, `looping` for loops, status QUEUED/PLAYING = playing), music streams use
  22 and 23 with 4 queued `ndspWaveBuf`s of 4096 frames. `nsamples` counts **frames** (per channel) for
  stereo PCM16. Mix: `mix[0]`/`mix[1]` = front left/right gain; rate per channel (`ndspChnSetRate`),
  linear interpolation. Samples and stream buffers are `linearAlloc`ed, and `DSP_FlushDataCache` runs
  before the DSP reads new data. A missing firmware makes core run silently (`audio::available()` false).
  Linking audio adds ~8 KB to every `.3dsx` (`ndspInit` runs in `nnh::init()`); the Ogg decoder only
  comes with music or Ogg sounds (~60 KB).
- One `fread` call on the romfs costs 6–10 ms on an Old 3DS whatever its size (750 KB in ~78 ms), so a
  streamed track's reads are moved off the frame by a read-ahead thread (D75, below).

## Threads: the read-ahead (D75)

The engine's only thread of its own (`read_ahead_3ds.cpp`); ndsp's (libctru, priority 0x18) is the other one
running beside the main thread.

- **Created** lazily at the first `asset_read_ahead()` (a streamed `music::play()`), with
  `threadCreate(fn, arg, 16 KB stack, prio, 0, false)` (`3ds/thread.h`): priority range 0x18–0x3F, lower is
  more urgent; the main thread is usually 0x30 (`svcGetThreadPriority(&p, CUR_THREAD_HANDLE)`, `svc.h`), and
  the thread takes **main − 1** (0x2F) so a freed chunk is refilled at once, while ndsp stays above both.
  **Core 0** (the application core): core 1 is the system's and slow to get time on an Old 3DS; the thread
  spends almost all its time blocked in the FS service, so it costs the main thread little.
- **Locks**: one `LightLock` with two `CondVar`s (`3ds/synchronization.h`: work for the thread, done for a
  read waiting on a chunk in flight) guards the rings; a per-stream `LightLock` keeps each `FILE` used by
  one thread at a time, and the file is read outside the global lock. A read in the frame that misses
  reads the file itself and re-aims the ring (while the thread reads that file, the miss waits for its read first:
  two reads). No `malloc` in the thread; the chunks are the memory core gave, and every stream it reads is
  unbuffered (`setvbuf(_IONBF)` in `asset_open()` and hot reload's `reload_stream_open()`), so newlib never
  allocates a buffer on its first read. Each `CondVar` has one waiter: `g_work` the thread, `g_done` the main
  thread (a read waiting for a fill, or a close). Memory must be 16-byte aligned (else the hint is declined).
  Load-time reads of other romfs files may queue behind a fill at the FS service (one 32 KB read, up to ~10 ms).
- **Close**: `asset_close()` stops the ring, waits for a fill in flight to end and detaches it before
  `fclose`, so core may free the memory after it. **Shutdown**: `assets_unmount()` (before `romfsExit()`)
  and the platform's shutdown set a quit flag, wake the thread and `threadJoin(t, U64_MAX)` + `threadFree`.
- **HOME and sleep**: nothing to do. On the HOME Menu the application's other threads keep running while
  `aptMainLoop()` holds the main thread: the read-ahead thread fills its free chunks (two reads at most) and
  sleeps on `g_work`, since no read frees one; nothing waits for it. In sleep the system stops everything; a
  read in flight ends after the wake-up. The main thread holds none of the locks while suspended. Verified on
  an Old 3DS XL (2026-12-09, `suspend.nnhs`): HOME once and three lid closes while streaming, music on after
  each, read-ahead hits growing, no wrong byte.
- **Byte check** (Debug/Development, `music::set_read_ahead_check()` → `asset_read_ahead_check()`): a stream
  hinted while it is on gets a scratch block of the ring's size (`malloc` at the hint, freed at the close), and
  each hit's range is read again on the main thread, under the file lock, and compared (`checked`,
  `mismatches`). It doubles that stream's reads, so the bench keeps it off. Checked on the console by
  `examples/audio/tests/verify.nnhs` (scripted: two streamed tracks, hits checked, no wrong byte) and
  `suspend.nnhs` (the same, then HOME and three lid closes by hand: the music goes on, read-ahead hits grow,
  at most 1 miss, no wrong byte, no warning). Both passed on an Old 3DS XL on 2026-12-09 (`verify.nnhs` twice:
  59 and 56 WAV hits, 3 and 3 Ogg hits, every one checked, 0 wrong).

## Getting it onto the console

- `.3dsx` + `.smdh`: `ctr_generate_smdh` / `ctr_create_3dsx` in CMake (see [cmake.md](cmake.md)).
- Send: Homebrew Launcher → **Y**, then `nnh run <game>` ([nnh tool](../guides/nnh-tool.md): its own netloader client,
  decision D23) or `3dslink <file>.3dsx -a <ip>` (`-a` takes only the IP).
- **Logs on the PC** (implemented): in Debug/Development builds started by 3dslink (`__3dslink_host` set),
  the platform library starts the socket service (`n3ds::network_start()`, `socInit` with a 1 MB buffer,
  reference-counted with the game's own use; `src/network_3ds.cpp`), connects to the PC on port 17491
  (`LINK3DS_COMM_PORT`) and `dup2`s the socket onto stdout/stderr, so every log line reaches the PC.
  Launch with `3dslink -s ...` so the PC keeps listening. We don't use libctru's `link3dsStdio()`: its
  `connect` blocks with no timeout, and when the PC isn't listening and its firewall drops the attempt
  the console hangs on a black screen. Our connect is non-blocking with a 1 s limit (`poll`; connected =
  `POLLOUT` without `POLLERR`/`POLLHUP` — `getsockopt(SO_ERROR)` reported a failure for a good
  connection on hardware; `link/src/net.cpp` does the same since NNH Link's first console try failed
  every connection with it); without a listening PC the game starts without logs. At shutdown, flush and `close()` fds 1 and 2 as well as the
  socket **before** `socExit()`, or newlib's exit-time stdio cleanup hangs the console on a black screen
  instead of returning to the Homebrew Launcher.
- **Console remote** (spec 013, Debug/Development; verified on an Old 3DS XL, 2026-11-21): `nnh run --script`
  and typed commands drive the game over that same log socket (`ctr::link_socket()`;
  [guide](../guides/testing-on-the-console.md)).
  - **Socket reads**: `src/remote_3ds.cpp` reads with `recv(..., MSG_DONTWAIT)` once per frame (inside the
    profile scope `remote`), at most what the 64-message queue has room for. `EAGAIN`/`EWOULDBLOCK`/`EINTR`
    mean "nothing yet"; `recv` returning 0 (the PC closed) or another error ends the remote for this run.
  - **Sends**: records go out after `fflush(stdout)`/`fflush(stderr)` (stdout is fully buffered on the
    socket, so earlier log lines stay first), in 16 KB pieces, blocking until written. `TCP_NODELAY` is set
    at the first remote send, so a log-only connection (`3dslink -s`, `nnh serve`) is unchanged.
  - **Read-back**: `src/remote_capture_3ds.cpp` copies a screen with `C3D_SyncDisplayTransfer` from its
    citro2d render target (`frameBuf.colorBuf`, `GX_BUFFER_DIM(240, 400|320)`, the target's own
    `transferFlags`, which must give linear `GX_TRANSFER_FMT_RGB8`, with `gfxGetScreenFormat()` =
    `GSP_BGR8_OES`) into one 288 000-byte `linearAlloc` buffer (from the first screenshot until the PC
    leaves or the game shuts down). `C3D_SyncDisplayTransfer` can return before its copy lands (its PPF wait
    may wake on the frame's own transfer): the buffer's last pixel is set to a marker first, and the CPU then
    waits (1 ms sleeps, `svcInvalidateProcessDataCache` each time, 100 ms at most) until it changes. The result is the framebuffer's
    layout: bytes B, G, R; screen columns left to right, each bottom to top. Confirmed on hardware: upright,
    not mirrored, the same colours as the simulator's screenshot; no fallback was needed. The read-back is
    refused while a frame is open (`ctr::Context::frame_open`): it must run after `end_frame()`.
  - **Measured costs** (Old 3DS XL, Development build, over Wi-Fi): a screenshot pair (top + bottom,
    ≈ 518 KB) takes **0.62–0.78 s**, during which the game doesn't run; that frame is logged as not
    representative. The per-frame poll (and a 12-byte tick every 4th frame) is too small to show: the tile
    gate ran attached to `nnh` with 4 layers + 300 sprites at avg 16.7 ms, worst 17.4 ms, 0 missed frames of
    600, and found limits of 6 layers / 600 sprites (spec 012 T3.9). Release builds have none of this code.
  - **Disconnect**: when `nnh` goes away (even killed without `Bye`), the next `recv` reports it and every
    remote control is released (checked on hardware with a held L).
- UDP on the console: answers to a socket bound to port 0 ("any") never arrived on hardware (NNH Link's
  search, 2026-11-21); bind a fixed port, as the Homebrew Launcher's netloader does (NNH Link binds 17492,
  `apps/nnh-link/src/net_client.cpp`). Sending broadcasts with `SO_BROADCAST` works.
- `.cia` (installable, spec 009): `nnh_add_game(... CIA UNIQUE_ID ...)` and the target `<game>_cia`; makerom (`-f cia -target t -exefslogo`, our RSF `cmake/3ds/nnhge.rsf`, the game's SMDH, a bannertool banner, the assets folder as romfs) and bannertool are fetched pinned on the first `.cia` build. Install with FBI over the network: `nnh install <game>` ([packaging guide](../guides/packaging.md)). romfs, saves on the SD card and exit to the HOME Menu work as in the `.3dsx`. The examples with a `.cia` are `audio` (`0xE0A01`) and, since spec 034, the NNH Link app (`0xE0A10`): from the HOME Menu it pairs and builds, but can't start a game (`n3ds::can_launch()` is false outside the Homebrew Launcher). Both ship in a release's `nnhge-X.Y.Z-3ds.zip` (`scripts/release/build_3ds.sh`).
- Launching another `.3dsx` from a homebrew app: libctru only offers `aptSetChainloader()` for installed
  titles; there is no 3dsx-to-3dsx API in libctru. The Homebrew Launcher uses Luma3DS's loader service
  `hb:ldr` (Rosalina) directly, and so does `<nnh/3ds/launch.hpp>` (spec 011,
  [api](../api/3ds-extensions.md)). Facts (Homebrew Launcher `source/loaders/rosalina.c`; Luma3DS
  `sysmodules/loader/source/{hbldr,3dsx}.c`; libctru `initArgv.c`, `apt.c`):
  - `svcConnectToPort("hb:ldr")`; command 2 SetTarget (`IPC_MakeHeader(2,0,2)`, static buffer 0 = the
    path **without** `sdmc:`), command 3 SetArgv (`IPC_MakeHeader(3,0,2)`, static buffer 1 = a 0x400-byte
    block: `u32` argc, then NUL-terminated strings, argv[0] the full `sdmc:/` path; the loader always
    copies 0x400 bytes).
  - The loader clears the target after each load (the next one is `/boot.3dsx`, the Homebrew Launcher);
    argv stays. It sets `RUNFLAG_APTCHAINLOAD` in every `.3dsx` it loads, so libctru's `aptExit()`
    relaunches the same title, which loads the current target: set the target, then return from `main`.
  - libctru turns the **last** argument, if it is `XXXXXXXX_3DSLINK_` (17 characters, the log host's
    `s_addr` in hex), into `__3dslink_host` and removes it from argv.

## Windows setup gotchas

- devkitPro's CMake toolchain **refuses a Windows-native CMake**; it must run from `C:\devkitPro\msys2`.
  Use `scripts/dkp.sh` from Git Bash. Install Ninja there once: `pacman -S --needed ninja`.
- The graphical installer edits the **system PATH** (prepends `c:\devkitPro\msys2\usr\bin`). On one
  machine it left a stray `"` at the end of the system PATH, which broke every user-PATH command in
  `cmd.exe`. If commands vanish from `cmd` after installing, check the end of the system PATH.
- PowerShell/cmd don't understand `/c/...` paths; use `C:\devkitPro\tools\bin\3dslink.exe` there.

## Further reading

- [devkitPro 3ds-examples](https://github.com/devkitPro/3ds-examples), [libctru](https://github.com/devkitPro/libctru), [citro3d](https://github.com/devkitPro/citro3d), [citro2d](https://github.com/devkitPro/citro2d)
- [3dbrew wiki](https://www.3dbrew.org/) — hardware and system reference
- Texture/VRAM rules: [devkitPro forum t=9219](https://devkitpro.org/viewtopic.php?t=9219), citro3d `source/texture.c`
- Memory split in practice: [sh23ds PERFORMANCE.md](https://github.com/ankushKun/sh23ds/blob/main/port/PERFORMANCE.md)

## Live values on the 3DS (spec 030)

`nnh run --tunes/--hold` adds `--nnh-hold` to the netloader's argv; `poll_dev_requests()` returns it once
(Development only) and core holds the game before frame 1. While paused, voices and streams are held with
`ndspChnSetPaused` (through `voice_pause`/`stream_pause`) and released for a stepped frame.

## Hot reload on the 3DS (spec 031)

Debug/Development only. Received files are written to the game's data folder on the SD card,
`sdmc:/3ds/<data folder>/.nnh_reload/<n>.bin` (through `nnh::fs`, wiped at the session's first batch and at shutdown),
and read before the romfs, which never changes. `reload_3ds.cpp` opens a received file with `fopen` under `fs_root()`;
its "shared" open of a packed asset is the plain romfs open (the romfs is read-only, so nothing can replace it under a
stream). Batches arrive over the same 3dslink log socket as spec 013's messages, paced by the game's ticks (64 KB, then
48 KB per tick); the transfer rate over Wi-Fi is measured in the console run (plan 031, stage 10).

## Floats on the 3DS (spec 037)

libctru starts the main thread (`__system_initSyscalls`) and every thread it creates (`initThreadVars`) with FPSCR =
`0x03000000`: **flush-to-zero** and **default NaN** on, round to nearest, no trapped exceptions (read from the installed
library's disassembly; plan 037). So a float result too small to be normal is zero, a subnormal operand reads as zero,
and every NaN an operation makes is `7FC00000`. The platform's float area (`float_env_3ds.cpp`) therefore sets
nothing: the mode is always on. It reads and clears FPSCR's cumulative bits UFC (bit 3) and IDC (bit 7) for
`nnh::floats::take_subnormal()` in Debug and Development, but the per-frame watch stays off there until the console
probe (`examples/determinism/tests/probe.nnhs`) has confirmed how those bits behave under flush-to-zero; the probe's
console run (Old 3DS XL, 2026-12-09) saw them set (`probe: flags seen 1`), and turning the watch on is part B of spec
037. What the simulator copies and what stays outside the promise:
[floats.md](../api/floats.md#what-the-promise-covers), guide [Determinism](../guides/determinism.md).
