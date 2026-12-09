# Plan 041: Stereo comfort and depth for 2D

Status: approved 2026-12-08 (written under the maintainer's delegation of specs 035–042; decisions D66, D67); **part A implemented 2026-12-08, console and Linux checks passed** (results at the end; reviewed and checked on Linux 2026-12-08; console 2026-12-08/09; AC-9's readout cost over its target, the measured numbers accepted as budgets by the maintainer, 2026-12-09)
Spec: [spec.md](spec.md) · Tasks: [tasks.md](tasks.md)

**Part A** is built now, on the PC, the Linux VM and in the 3DS code: the numbers of stereo (FR-1 – FR-4), 2D at a
depth in frames that draw 3D (FR-5 – FR-8), the comfort limits (FR-9 – FR-11), the readout and HUD zones (FR-12 –
FR-14), anaglyph and side-by-side pictures and `nnh run --eye` (FR-15, FR-16) and FR-17 for all of them. Its console
run (the costs; the maintainer's yes/no at two slider positions) was done on 2026-12-08/09. **Part B** is spec Q4: a frame with 2D
parallaxes and no 3D draws shows two pictures, without linking 3D code; it is planned here and built after part A's
console run, with its own.

The branch `feat/041-stereo-comfort` stacks on spec 040's part A (the near fade, draw groups and billboards are
here).

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | One API. The shifts, the limits, the comfort depth and the readout are core logic; no backend changes for part A (the near plane is a matrix entry core already builds; 2D items arrive shifted). The simulator and the 3DS get the same items and matrices |
| II 3DS constraint | ✅ | No new pass (constraint II: the second eye already costs 3.50 ms in the heaviest scene): a shift is an add per 2D item per eye, done only when a parallax is set. Memory: 64 B of layer tables, 64 B of zones; `DrawCommand` stays 72 B (flags packed); tile and particle splits grow by 2 B (they have room). Readout < 0.05 ms for 64 draws (AC-9 target, Development) |
| III Build speed | ✅ | `<nnh/stereo.hpp>` includes only `<nnh/gfx.hpp>`; `<nnh/gfx3d.hpp>` gains no include (Release-empty calls are plain functions whose bodies are empty in Release, not inline `if constexpr` needing `<nnh/build.hpp>`). Small new `.cpp` files |
| IV Event-driven | ✅ | No events: settings and queries (query for state); the readout is read, not published |
| V No hidden costs | ✅ | No allocation; no `virtual`; with no parallax, no limit and no zones the frame records, orders and submits as today (one flag test per frame for 2D, one per frame for the limits, readout off in Release) |
| VI Spec + test first | ✅ | Formulas, inverse, helpers, rounding, clamps, the comfort depth and pair, the readout and the picture composition are pure and tested first; the fake platform's eye log and pixels for integration |
| VII Small files | ✅ | One concept per file: `stereo_math.cpp`, `comfort.cpp`, `stereo_readout.cpp`, `stereo_layers.cpp`, `stereo_shift.cpp`, `stereo_pictures.cpp` |
| VIII Documented API | ✅ | Header comments, `docs/api/stereo.md` (new), `gfx3d.md` "Stereo" and "Comfort", the testing guide and `nnh-tool.md`, a "Comfortable stereo" guide section, the models comfort page |
| IX Clean and legal | ✅ | Own code; the formula is the engine's own projection |
| X Safe by default | ✅ | Invalid values (non-finite, out of range, the bottom screen, a bad layer) assert in Debug/Development and are ignored in Release; limits default off |
| XI Opt-in, never in the way | ✅ | Each part optional; a 2D game links no 3D code (the 2D side is in the gfx module; the depth form, limits and readout in the 3D module) |
| XII Keep the promise | ✅ | New experimental header `<nnh/stereo.hpp>`; additions to the experimental `<nnh/gfx3d.hpp>`; no stable header changes; the `.nnhs` option and `nnh run --eye` stable from their release (Q13); goldens unchanged |

## Design

### Decisions

- **D66 (new):** 2D at a stereo depth: a parallax in pixels at slider 1, per layer or per draw scope, in the new
  experimental `<nnh/stereo.hpp>`; applied by core as whole-pixel shifts of the built 2D pass in each eye; the right
  eye takes the odd pixel. See [decisions.md](../../docs/architecture/decisions.md).
- **D67 (new):** stereo comfort: the front limit by each eye's near plane at the comfort depth with spec 040's near
  fade before it; the back limit by a separation cap; the numbers of stereo as pure functions; a Debug readout from
  the culling spheres; `nnh` composes anaglyph and side-by-side pictures.
- D43 holds (3D between the 2D layers; the 2D slices are the 2D-only submission's, now shifted per eye; budgets
  spent once). D64 holds (a draw that can fade turns blended for the frame; the comfort fade is one more reason).
  D41 holds (pure math in a fixed order, `-ffp-contract=off`).

### The answers in short

Q1 fade and cut together. Q2 pixels (`<nnh/stereo.hpp>`) and depth (`gfx3d::set_layer_depth`). Q3 whole pixels,
right eye takes the odd one. Q4 yes, part B. Q5 zones in the engine, 4 at most. Q6 bounding spheres. Q7 red/cyan on
request (`screenshot NAME anaglyph`). Q8 off. Q9 a new experimental header. Q10 the comfort page at 0.5 and 1, three
questions each. Q11 both; the guide teaches the 2D draw for a pixel-sized reticle. Q12 limits hold 3D and 2D; the
readout counts 3D. Q13 stable from their release.

### The numbers

The top screen is 400 × 240. For a perspective camera with stereo on, at slider `s`, with `strength` (0 = focal /
20) and focal distance `f`, `K = 120 / tan(fov_y / 2)` (= P[0][0] × 200):

- the frame's separation `e = s × strength`, capped by `max_behind > 0` to `e ≤ max_behind × f / K` (so infinity's
  parallax `K × e / f` is at most `max_behind`);
- the parallax of a view depth `d > 0`: `p(d) = K × e × (1/f − 1/d)` px (positive behind the screen, 0 at `f`,
  `K e / f` at infinity, unbounded in front);
- **computed**, for FR-1's exactness, by the same code `to_screen(camera, point, eye, slider)` uses: the two eyes'
  projections (`make_eyes`) of the view-axis point at `d`, right minus left. It is pure and needs no `init()`;
- the depth of a parallax `q`: `1/d = 1/f − q / (K e)`; none when `q ≥ K e / f` (at or beyond infinity's), when
  `e = 0` (one picture) or the camera is orthographic;
- the comfort depth for `max_pop_out = L > 0`: `d_L = 1 / (1/f + L / (K e))`; the fade's far end
  `d_F = 1 / (1/f + max(L − comfort_fade, 0) / (K e))`;
- pixels per unit at depth `d`: `K / d` (orthographic: `240 / ortho_height`); the visible area at `d`:
  `{400, 240} / (pixels per unit)`; the view depth of a world point: `−(view × point).z`.

`set_stereo_intent(camera, screen_depth, max_infinity)` sets `focal_distance = screen_depth` and `strength =
max_infinity × screen_depth / K` (at slider 1 the parallax of infinity is then `max_infinity`); invalid arguments
assert and leave the camera.

### Public API

`<nnh/stereo.hpp>` (new, experimental; includes only `<nnh/gfx.hpp>`):

```cpp
namespace nnh::stereo {

/// |parallax| accepted (pixels at slider 1); more asserts and is clamped.
inline constexpr float kMaxParallax = 255.0f;

/// A layer's stereo depth on the top screen as a parallax in pixels at slider 1: negative in front of the screen,
/// positive behind, 0 (the default) at screen depth. Scaled by the slider, clamped by the camera's comfort limits,
/// split into whole pixels per eye (eye_shift). Acts in frames that draw two pictures (part A: frames with 3D draws).
/// Persistent until changed; reset by init(). The bottom screen asserts. A gfx3d::set_layer_depth() on the same layer
/// is replaced.
void set_layer_parallax(Screen screen, int layer, float pixels);
float layer_parallax(Screen screen, int layer);
void reset_layers(Screen screen);

/// Draws recorded while a scope lives (sprites, text, shapes, tile layers, particles, a UI's draw()) carry `pixels`
/// instead of their layer's parallax. Scopes nest; the destructor restores the outer one. Not movable.
class ParallaxScope {
public:
    ParallaxScope(Screen screen, float pixels);
    ~ParallaxScope();
    ParallaxScope(const ParallaxScope&) = delete;
    ParallaxScope& operator=(const ParallaxScope&) = delete;
private:
    std::int16_t previous_;
    bool top_;
};

/// The whole-pixel moves of the two eyes for a parallax already scaled to the current slider (Q3): P = round half
/// away from zero; left = −floor(P / 2), right = P − floor(P / 2). Pure.
struct EyeShift { int left = 0; int right = 0; };
EyeShift eye_shift(float parallax);

} // namespace nnh::stereo
```

`<nnh/gfx3d.hpp>` (experimental additions):

```cpp
struct StereoSettings {
    bool enabled = true;
    float strength = 0;
    float focal_distance = 5;
    // Spec 041 (experimental): comfort limits, pixels at the current slider; 0 = none (FR-9 – FR-11).
    float max_pop_out = 0;   ///< nothing drawn stands further in front (3D faded and cut, 2D clamped)
    float max_behind = 0;    ///< caps the separation: infinity at most this far behind
    float comfort_fade = 2;  ///< 3D fades out over this many pixels of parallax before max_pop_out (≥ 0)
};

/// Last frame's stereo extremes (FR-12, FR-13; Debug/Development; zeros in Release). Parallaxes in pixels at the
/// frame's slider, from each draw's bounding sphere (conservative; see docs/api/gfx3d.md#comfort).
struct StereoReadout {
    bool stereo = false;      ///< the frame drew two pictures (else every value below is 0 / −1)
    float nearest = 0;        ///< the most negative parallax (in front)
    float farthest = 0;       ///< the most positive (behind)
    int nearest_draw = -1;    ///< the draw's index in the frame's call order (draws and billboards), −1 = none
    int farthest_draw = -1;
    bool under_zone = false;  ///< a draw in front of the screen overlapped a HUD zone
    float zone_nearest = 0;   ///< the most negative parallax under a zone
    int zone_draw = -1;
    int frames_over = 0;      ///< stereo frames since set_hud_zones() with zone_nearest < −threshold
    int frames = 0;           ///< stereo frames since set_hud_zones()
};

namespace gfx3d {
// The numbers of stereo (FR-1 – FR-4): pure, the same bits everywhere, no init() needed.
float view_depth(const Camera3D& camera, Vec3 world_point);
/// The separation of a point at view depth `depth` (> 0) between the eyes at `slider`, pixels: + behind, − in front,
/// 0 on the focal plane or in a one-picture frame. Equals the per-eye to_screen difference on the view axis.
float parallax(const Camera3D& camera, float depth, float slider);
/// The view depth whose parallax is `pixels`; false (depth untouched) when none has it.
bool depth_at_parallax(const Camera3D& camera, float pixels, float slider, float& depth);
float pixels_per_unit(const Camera3D& camera, float depth);
Vec2 visible_size(const Camera3D& camera, float depth);
/// focal_distance = screen_depth; strength so that infinity is max_infinity_pixels behind at slider 1.
void set_stereo_intent(Camera3D& camera, float screen_depth, float max_infinity_pixels);
/// Where max_pop_out starts to act at `slider` (the cut: nothing nearer is drawn); 0 when it acts nowhere (no limit,
/// one picture, or nearer than the near plane).
float comfort_depth(const Camera3D& camera, float slider);

/// FR-5's depth form: the layer's parallax is that of `depth` with the screen's camera, each frame (0 = screen
/// depth again). Replaces a stereo::set_layer_parallax() of the layer.
void set_layer_depth(Screen screen, int layer, float depth);

/// FR-13: up to 4 screen rectangles where the HUD sits at screen depth; `threshold` pixels of pop-out counted by
/// frames_over. Resets the counts. count 0 = none. Debug/Development; Release: ignored.
void set_hud_zones(Screen screen, const Rect* zones, int count, float threshold = 0);
/// Last frame's readout (FR-12 – FR-14). Release: StereoReadout{}.
StereoReadout stereo_readout();
} // namespace gfx3d
```

The pixel form needs nothing from 3D; the depth form is resolved by the 3D module when the frame ends (it writes
the layer's parallax for that frame), so a 2D game never links it.

### How a stereo frame draws

`gfx3d_submit_screen` (screen_pass.cpp) after this plan:

1. `make_eyes(cam, slider)` applies the back cap (`e`) and, with `max_pop_out`, sets each eye's projection near plane
   to `max(near_plane, d_L)` (D67). One picture: unchanged, bit for bit.
2. `prepare()` passes `Comfort{start = d_L, end = d_F}` to the fade step: every world/overlay record (billboards
   included) has its near pair replaced by the comfort pair when that ends farther; a record the pair can bite turns
   blended (spec 040's rule). Background records are untouched. In Debug/Development `stereo_readout_frame()` runs
   over the visible records' spheres (FR-12, FR-13).
3. The 3D module resolves `set_layer_depth` layers to parallaxes with the centre camera and hands the 2D module a
   `Shift2D{slider, front clamp = max_pop_out, back clamp = max_behind}` (clamps in pixels at the slider; 0 = none).
4. Per eye, `gfx_submit_slice(..., shift)` moves each item of the slice by its eye's whole-pixel shift before
   `draw_2d`, tile quads after `expand`, particle items through the particle ops' new `dx` argument; the debug pass is
   drawn later, unmoved. When no parallax is set this frame (`any_parallax` false) the step is skipped.

The item's parallax: its command's own (a scope) else its layer's; shift = `eye_shift(clamp(parallax × s, −front,
back))[eye]` (clamps only when set; since the review, `s` is the frame's separation over slider 1's, which is the
slider unless `max_behind` caps it: [review S1](../../docs/reviews/2026-12-08-spec-041.md)). Shifts are applied to the pass in place for eye 0 and adjusted by the difference
for eye 1 (the pass is rebuilt every frame).

### The readout (Debug/Development)

For each visible record (centre view space `c`, radius `r`): nearest depth `max(−c.z − r, cut)`, farthest
`−c.z + r` (background: infinity), with `cut = max(near, d_L)`; their parallaxes update the frame's extremes and the
draw indices (call order). With zones: a sphere's screen rectangle is its centre's pixel ± `r × K / nearest`
(the whole screen when the sphere reaches the cut); one overlapping a zone with a negative nearest parallax updates
`zone_nearest`. At the frame's end: `frames` +1 and `frames_over` +1 when `zone_nearest < −threshold`. The overlay's
Stats page gets one line through the 3D ops (`stereo -9.8#3 +10.4#0 hud -1.5 7/100`). Release: the function bodies
are empty (`if constexpr (!build::kDevToolsEnabled) return {};`), `set_hud_zones` ignores its arguments.

### `nnh`

- `screenshot NAME anaglyph` (parser: `eyes` or `anaglyph`; `anaglyph` asks for the right eye like `eyes`): when
  both top pictures of a request have arrived the runner adds two jobs, `…-top-anaglyph.png` and `…-top-sbs.png`,
  from `stereo_pictures.cpp` (pure on `RgbImage`: anaglyph = (left.r, right.g, right.b); side by side = 800 × 240).
  A one-picture frame gives the same picture twice (the contract returns the left for the right), so the anaglyph is
  the picture itself and the two halves are equal: the script still passes.
- `nnh run --pc --eye left|right|anaglyph` sets `NNH_SIM_EYE` for the simulator (`run_pc.cpp`'s `set_env`); refused
  without `--pc`. Interactive typed `screenshot` accepts the same option.

### Events introduced

None (settings and queries; IV: query for state).

### Files

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `engine/core/include/nnh/stereo.hpp` | new | D66's pixel form: layer parallaxes, `ParallaxScope`, `eye_shift` |
| `engine/core/include/nnh/gfx3d.hpp` | changed | `StereoSettings` limits, `StereoReadout`, the numbers, `set_stereo_intent`, `comfort_depth`, `set_layer_depth`, `set_hud_zones`, `stereo_readout` |
| `engine/core/src/gfx/stereo_layers.cpp` | new | the layer table, the current scope parallax, `eye_shift`; `any_parallax` per frame |
| `engine/core/src/gfx/stereo_shift.hpp/.cpp` | new | pure: an item's shift for an eye (parallax, slider, clamps); moving a slice's items and tile quads |
| `engine/core/src/gfx/draw_list.hpp/.cpp` | changed | `DrawCommand`: the three bools packed into `flags`, an `int16 parallax` (1/16 px, `kLayerParallax` sentinel); `build()` copies it to a per-item array and into `TileSplit` |
| `engine/core/src/gfx/draw2d.cpp`, `draw_text.cpp`, `tile_batches.cpp`, `particle_batches.cpp` | changed | record the current scope's parallax; the particle ops' `submit` gains `dx` |
| `engine/core/src/gfx/gfx_frame.cpp`, `gfx_internal.hpp`, `gfx_state.hpp` | changed | `gfx_submit_slice(…, const Shift2D*)`; the per-item parallax array (2 B × max_draws, allocated with 3D on) |
| `engine/core/src/gfx3d/eye_setup.cpp`, `pass3d.hpp` | changed | the back cap and the comfort near plane in `make_eyes` |
| `engine/core/src/gfx3d/stereo_math.cpp` | new | pure: `view_depth`, `parallax`, `depth_at_parallax`, `pixels_per_unit`, `visible_size`, `set_stereo_intent` |
| `engine/core/src/gfx3d/comfort.hpp/.cpp` | new | pure: the comfort depth and fade pair, `comfort_depth`, the 2D clamps for a frame |
| `engine/core/src/gfx3d/fades.hpp/.cpp` | changed | `record_fades` takes the comfort pair (the farther-ending near pair wins) |
| `engine/core/src/gfx3d/stereo_readout.hpp/.cpp` | new | pure core of the readout over spheres and zones; `set_hud_zones`, `stereo_readout`; the overlay line |
| `engine/core/src/gfx3d/layer_depth.cpp` | new | `set_layer_depth` and its per-frame resolution |
| `engine/core/src/gfx3d/screen_pass.cpp`, `gfx3d_state.hpp`, `gfx3d_ops.cpp`, `camera3d.cpp` | changed | steps 1–4 above; limit checks in `set_camera` |
| `engine/core/src/debug/overlay.cpp`, `gfx/gfx3d_hook.hpp` | changed | the stereo line on the Stats page |
| `engine/core/CMakeLists.txt` | changed | new sources |
| `engine/platforms/fake/…` | changed | per-eye log of `draw_2d` items and tile quads (x of each), so tests read each eye's list |
| `tools/nnh/src/remote/stereo_pictures.hpp/.cpp` | new | pure anaglyph and side-by-side of two `RgbImage`s |
| `tools/nnh/src/remote/script_parser.cpp`, `script.hpp`, `script_runner.cpp/.hpp`, `script_interactive.cpp` | changed | the `anaglyph` option; holding the left picture until the right arrives |
| `tools/nnh/src/cli.cpp`, `commands/run_pc.cpp` | changed | `--eye` |
| `tests/gfx3d/test_stereo_math.cpp`, `test_comfort.cpp`, `test_stereo_readout.cpp`, `test_stereo_pixels.cpp` | new | AC-1, AC-4, AC-5 |
| `tests/gfx/test_stereo_shift.cpp`, `test_stereo_layers.cpp` | new | AC-2, AC-3 |
| `tools/nnh/tests/test_stereo_pictures.cpp`, `test_script_parser.cpp`, `test_cli.cpp` | new / changed | AC-6 |
| `examples/models/comfort_scene.hpp/.cpp`, `comfort_self_check.cpp`, `tests/comfort.nnhs`, `tests/comfort_bench.nnhs` | new | AC-8, AC-9: the comfort page, its self-check, scripts |

### Data and memory

- 2D: a `float[16]` layer table and a `float[16]` depth table for the top screen (128 B), the scope's current value
  (2 B); `DrawCommand` keeps 72 B (`ignore_camera`, `flip_x`, `flip_y` into one `flags` byte frees two bytes for
  `int16 parallax`); `TileSplit` gains an `int16` (8 → 10 B, 12 with padding; `kMaxTileBatches` entries); a per-item
  `int16` array of `max_draws` entries, allocated only when 3D is on (2 KB at 1024 draws). If packing the flags
  turns out to touch too much, the fallback is +4 B per `DrawCommand` (recorded as a stage refinement).
- 3D: three floats in `StereoSettings` (each `Camera3D` +12 B); zones 4 × `Rect` + threshold; readout state ~64 B.
  Nothing per draw.
- Time: no parallax → one flag test per frame; with parallaxes, one add per item per eye and per tile quad. Limits:
  two divisions per frame, one branch per record. Readout (Development): two parallaxes (two divisions) per visible
  record, four rectangle tests with zones. Targets (AC-9; measured 2026-12-08, gfx3d.md "Costs"): 2D at a depth adds no submission and no
  measurable frame time; readout < 0.05 ms for 64 draws.

### Platform work

- **pc**: nothing in part A (items arrive moved; the near plane is in the projection core builds; `NNH_SIM_EYE`
  exists).
- **3ds**: nothing in part A. Part B moves the stereo switch (`gfxSet3D`, the eye targets) to the 2D side.
- **fake**: per-eye logs of 2D items and tile quads; `enable_pixels_3d` pixels for the cut and the fade.

### Part B design (Q4)

A frame with no 3D draws but a parallax that moves something draws two pictures: `platform::set_stereo`/`select_eye`
move from the 3D contract (`video3d.hpp`) to the 2D one (`video.hpp`, implemented by every platform's 2D part; the
PC's `eyes_pc.cpp` and the 3DS's eye targets then link without 3D), and `submit_screen` runs the 2D slices once per
eye with the same shifts. The slider alone scales the pixel form (no camera: no limits unless a part-B setting
`stereo::set_limits(front, back)` gives them to 2D-only games). Console run: a layered 2D scene (four layers at
−6, 0, +4, +8 px) at three slider positions, yes/no, and the cost of the second picture.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1 | `test_stereo_math.cpp`: over a grid (fov 40/60/90°, focal 2/5/12, strength 0/0.3, slider 0/0.25/0.5/1, depths 0.5…1000) `parallax` equals `to_screen(…, Right) − to_screen(…, Left)` bit for bit on the view axis; 0 at the focal plane; one picture → 0; infinity at the defaults and 60° = the exact tested number (≈ 10.39 px) (AC-1) |
| FR-2 | `test_stereo_math.cpp`: round trip `depth_at_parallax(parallax(d)) ≈ d` (relative 1e-5); a parallax ≥ infinity's, slider 0 and orthographic answer false and leave the output (AC-1) |
| FR-3 | `test_stereo_math.cpp`: `pixels_per_unit` and `visible_size` against `to_screen` of points at the visible area's edges (within 1/64 px); `view_depth` = `to_screen().depth`; `set_stereo_intent(6, 8)` → parallax(6) = 0, parallax(1e6) ≤ 8 (AC-1) |
| FR-4 | the tests above run in `nnh_tests` without `nnh::init()`; the comfort self-check's sum equal on PC, Linux (32-bit too) and the console (`84ADFF09`, 2026-12-09) |
| FR-5 | `test_stereo_layers.cpp`: a layer at −6 px, slider 1, fake platform: the left and right logs place its sprite, text, rectangle and tile quads 6 px apart (−3/+3 … per the rule) and other layers identically; `set_layer_depth` gives the layer the parallax of that depth (AC-2) |
| FR-6 | `test_stereo_layers.cpp`: a sprite drawn in a `ParallaxScope` of `parallax(cam, to_screen(p).depth, 1)` at `to_screen(p).pixel` is within one pixel of each eye's `to_screen(cam, p, eye, s)` at s = 1 and 0.5; scopes nest and restore (AC-3) |
| FR-7 | `test_stereo_layers.cpp`: slider 0.5 → 3 px; slider 0, stereo off, orthographic, a frame without 3D → one list equal to the list without parallaxes (AC-2) |
| FR-8 | `test_stereo_shift.cpp`: `eye_shift` table (5 → −2/+3, −5 → +3/−2, 0.5 → 0/+1, −0.5 → +1/0, 2.49 → −1/+1); `test_stereo_layers.cpp`: `gfx::stats()` tiles/particles once per frame; the debug pass's items at the same x in both eyes (AC-2) |
| FR-9 | `test_comfort.cpp`: `d_L`, `d_F` closed forms against `parallax`; the near pair replaced only when farther; `test_stereo_pixels.cpp` (fake pixels): a sphere stepped towards the camera with a limit of 8 px at slider 1 and 0.5: no lit probe nearer than `d_L`, the readout never below −8; `max_behind = 6`: a far object never above +6; a 2D layer at −20 px clamped to −8 (AC-4) |
| FR-10 | `test_comfort.cpp`: slider 0 → `comfort_depth` 0, `make_eyes` bit for bit the camera's; `test_stereo_pixels.cpp`: slider 0 frames equal with and without a limit (pixels); `comfort_depth(s)` = `depth_at_parallax(−8, s)` (AC-4) |
| FR-11 | the models `stereo.nnhs` `B3550D40` and every existing gfx3d test unchanged (AC-7) |
| FR-12 | `test_stereo_readout.cpp`: three spheres at known depths → extremes and draw indices; background at infinity; a sphere through the cut reported at the cut (AC-5) |
| FR-13 | `test_stereo_readout.cpp`: a zone over the nearest object → `zone_nearest` equals its pop-out, none without overlap; 100 frames with 7 past the threshold → `frames_over` 7, `frames` 100 (AC-5) |
| FR-14 | the overlay line (`test_stereo_readout.cpp` formats it); the comfort page logs `comfort: …` lines that `comfort.nnhs` expects in the simulator and on the console (PASS, 2026-12-09) (AC-8) |
| FR-15 | `tools/nnh/tests/test_stereo_pictures.cpp`: anaglyph channels, side-by-side size and halves; parser accepts `anaglyph`, refuses others; `comfort.nnhs` in the simulator writes the five PNGs (AC-6) |
| FR-16 | `test_cli.cpp`: `--eye` parsed, refused without `--pc` and with a bad value; a captured window screenshot under `nnh run --pc --eye right` and `anaglyph` (AC-6, by hand once, attached to the tasks) |
| FR-17 | the Release presets build the comfort page with readout calls and zones (reads zeros: a line the page logs in Release); the allocation counter reads 0 over a frame using every option; all goldens unchanged (AC-5, AC-7) |
| AC-9 | `comfort.nnhs` and `comfort_bench.nnhs` on the Old 3DS XL (both PASS, 2026-12-08/09; the readout 0.1191 ms for 64 draws, over target): six yes/no answers, the readout's cost, frame time with and without 2D parallaxes, numbers into the docs with the bench case and date |

## Risks and alternatives

- **Packing `DrawCommand`'s flags** touches every place that reads `ignore_camera`/`flip_x`/`flip_y` (internal, the
  draw list and its tests). Fallback: +4 B per command.
- **The near-plane cut and depth precision**: a farther near plane only improves depth precision; a draw wholly
  nearer than the cut is clipped by the GPU (no extra culling in part A; counted as drawn). The 3DS clips against
  the projection's near plane like the simulator (the console probes confirm).
- **The fade across large triangles** cannot reach zero inside a triangle whose vertices straddle the range; the cut
  then gives a hard edge there (documented: subdivide near geometry, as spec 040 says).
- **The back cap changes depth for the whole picture** at high slider values; it is off by default and documented.
- **Shifted 2D at the screen's edge** leaves a column of the clear colour on one side in one eye (as any stereo
  content at the edge); documented with a suggestion (a frame or a margin).
- **Readout precision**: spheres over-report large meshes; documented, and a game can exclude scenery by reading
  `nearest_draw`.
- Rejected: a per-eye second 2D pass (CPU twice), half-pixel shifts (soft text, Q3), new members in the stable 2D
  option structs (Q9), shrinking the separation for the front limit (pumping depth, Q1), a per-pixel readout (a
  read-back each frame).

## Constitution Check (after design)

Unchanged from the check before design. The design adds one public header (experimental, one include) and keeps
`<nnh/gfx.hpp>` and the platform contract unchanged in part A; part B's contract move (the eye selection to
`video.hpp`) is checked again when it is built.

## Stage 0 results (2026-12-08)

At `d37e28a`: `ctest` pc-debug and pc-release green at spec 040's second review (`1f4fa5b`); models `stereo.nnhs`
PASS `B3550D40` and `presentation.nnhs` PASS `02D1A0A8` in the simulator (pc-debug). 3ds-release `.text`: `models`
343 804 B, `hello` 202 116 B. `sizeof(DrawCommand)` = 72 on PC (now a `static_assert` in `test_draw_list.cpp`; the
3DS build compiles the same layout: no pointers, every member ≤ 4 bytes).

## Stage refinements (part A, built 2026-12-08)

- **Stage 1.** `depth_at_parallax` round-trips `parallax` within 1e-4 of the depth up to 40 units, not 1e-5: the pixel
  values carry ~1e-5 px of rounding (they are near 200) and far depths amplify it by d² / (K e); far depths are
  compared in pixels (`stereo_math_depth_round_trip`). `parallax` evaluates the eyes' projections of the centre view's
  axis point directly (no world point), so it needs no camera pose and is bit for bit `to_screen`'s difference for a
  camera at the origin (504 grid cases) — the pose only adds the rounding of the view transform.
  A comfort depth beyond the far plane is capped at 0.999 × far (an empty picture rather than an invalid projection).
- **Stage 2.** `DrawCommand`'s flags became one byte of bit-fields (`bool ignore_camera : 1` …) instead of a `flags`
  byte with masks: every reader and writer compiles unchanged, the command stays 72 B. The scope's parallax is stamped
  by `DrawList::record` (every 2D path goes through it), only on the top screen. The fake platform already logs every
  `draw_2d` item and tile quad of both eyes in order, so no per-eye log was added. The per-eye moves are done by the
  3D module (`gfx3d/layer_depth.cpp` `stereo_2d_left/right`), so `gfx_frame.cpp` only gained a `split_dx` argument
  (tile quads moved in `TileBatches::expand(…, dx)`, particles in `ParticleBatches::submit(…, dx)`): a 2D-only game
  links none of the shift code. **AC-3's "within one pixel"** holds for the separation (within ½ px of the eyes'
  `to_screen` difference); each eye is within **1.25 px** (½ from snapping the position, ¾ from the odd pixel Q3 gives
  the right eye) — the test states it (`stereo_layers_scoped_sprite_within_a_pixel_of_eye_to_screen`) and stereo.md
  documents it.
- **Stage 4.** The readout runs in its own loop after `prepare()` (`read_stereo`), so the Development scope
  "stereo readout" measures it alone (the bench reads it). A sphere wholly nearer than the cut is not read (nothing of
  it is drawn). The zone rectangle uses `P[1][1]`, the same pixels per unit as `K`.
- **Stage 5.** The `.nnhs` error for a bad screenshot option now names both options. The anaglyph and side-by-side
  jobs are added when the right eye's picture arrives (after the `-top-right.png` job). `nnh run --pc --eye` needed
  one simulator change: a run driven by `nnh` forced the left eye after reading `NNH_SIM_EYE`; now it starts on the
  left (not window.ini's eye) and `NNH_SIM_EYE` wins (`window_pc.cpp`).
- **Stage 6.** The comfort page is a scene of its own (`comfort_scene.*`, `comfort_draw.cpp`, `comfort_bench.cpp`),
  RIGHT in the showcase. Its self-check covers the pure numbers and the eye shifts (a readout needs a frame: the check
  pose's readout line is the fixed one instead — a crate through the cut reads exactly −8.00 at slider 1 and 0.5). The
  six yes/no questions are written in `comfort.nnhs`'s header and asked by the session while the page is shown (a
  script run takes the console's controls, so the game can't read the maintainer's answer).

## Part A results (2026-12-08, PC)

- Unit tests: `nnh_tests` 4 478 → 4 518 (stereo math, comfort, eye shifts, layers on the fake platform, pixels
  through the fake rasteriser, the readout, fades, the draw list, particles); `nnh_tool_tests` 413 (pictures, parser,
  runner, cli). `ctest` pc-debug (416) and pc-release (365) 100 % passed; every earlier golden unchanged (models
  `A3BF4EDF`, `stereo.nnhs` `B3550D40` and `presentation.nnhs` `02D1A0A8` re-run PASS after the changes).
- `scripts/vm_check.sh fast` (Linux GCC 13, ASan/UBSan): 4 518 / 413 / 333 tests, 0 failures, no warnings. Its first
  run found two `-Wmissing-field-initializers` warnings (`ScriptRunner::Sent`) and one ASan-only failure
  (`stereo_pixels_no_limit_order_unchanged` compared `Draw3D` with `memcmp`, padding included): both fixed. No new
  fuzz target.
- `comfort.nnhs` PASS in pc-debug and pc-dev: self-check `13D25C09`, `comfort: readout mono` at slider 0,
  `nearest -8.00#1 hud -8.00 over 1/1` at 1 and 0.5, five PNGs per screenshot (read back: the HUD 6 px apart in the
  side-by-side pair at −3 px, the mono anaglyph without fringes).
- `comfort_bench.nnhs` (pc-dev, 120 frames, PC numbers only): 2D flat 256 `sub 4.14 ms`, 2D at depth 256 `sub 3.99 ms`,
  both 16 submissions (no extra submission); readout over 64 draws 0.0038 ms. The console's numbers (AC-9, 2026-12-08): 2D flat `sub 4.835 ms`, at depth `sub 5.293 ms`, both 16 submissions; readout over 64 draws 0.1191 ms.
- `nnh run models --pc --eye right` / `--eye anaglyph`: window pictures `build/logs/s041-nnh-run-eye-right.png` and
  `-anaglyph.png`, identical to the direct runs with `NNH_SIM_EYE` (read back).
- 3ds-release and 3ds-dev build without a warning; `.text` `models` 357 872 B (+14 068: the comfort page and the
  engine's part), `hello` 202 460 B (+344: the scope stamp in `DrawList::record`, the split's parallax).
  `check_release_strings.sh` reports `dev_pause` in every Release `.elf` (`hello` too): it was there before this spec.
