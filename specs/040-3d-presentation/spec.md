# Spec 040: 3D presentation: billboards, overlays, fades and blend modes

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open questions); the ten open questions decided the same day, each with its reason below; [plan](plan.md) and [tasks](tasks.md) written (D64, D65): **part A** (billboards, batches, additive, overlay, fades, background) is built first, **part B** (fog, saturation) after its console spikes. **Part A implemented, console and Linux checks passed** (2026-12-07, on the PC and Linux; console on the Old 3DS XL 2026-12-08, AC-10's costs measured, its targets not all met: the measured numbers accepted as budgets by the maintainer, 2026-12-09; [reviewed](../../docs/reviews/2026-12-07-spec-040.md) twice, the second time 2026-12-08); **part B implemented, console and Linux checks passed** (2026-12-11: fog by the fog unit with a shared 128-entry table in a W-buffer pass, saturation by combiner stages 3-5 with mask `0x4`; [reviewed](../../docs/reviews/2026-12-11-spec-040-part-b.md); `fog_grey.nnhs`, `presentation.nnhs` and `presentation_bench.nnhs` PASS on the Old 3DS XL, fog on a full screen +0.03 ms (AC-10 met), costs in gfx3d.md; Linux: GCC 14, 32-bit and ASan unit runs clean)
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 026](../026-3d-foundation/spec.md) (meshes, materials, the 3D pass, stereo, the CPU rasteriser of
the simulator, pixel probes). Works with [spec 041](../041-stereo-comfort/spec.md) (stereo comfort uses the near
fade; its 2D draw at a depth is the other way to put a marker on a 3D target, see FR-7),
[spec 038](../038-measuring-a-frame/spec.md) (the submission count, the rule for measured costs) and
[spec 024](../024-particles/spec.md) (2D particles; see the non-goals) without needing them.
Source: the game-gaps study,
[S6](../../docs/plans/2026-12-07-game-gaps.md#s6-3d-presentation-billboards-overlays-fades-and-blend-modes) (entries
G-18 – G-22, G-24, G-25; the first game's feedback entries FB-011, FB-016, FB-024, FB-045, FB-054 and the fades of
FB-033). Optional for games (constitution XI); on only when 3D is on.

## Problem and goal

Spec 026 draws lit and unlit meshes, opaque, cut-out or blended. A 3D game also needs a handful of small things to
make its world *look* right, and today each is a workaround. The first game on the engine, a rail shooter, shows
the list. Its reticle, halos and sparks are quads it builds itself and turns to the camera by hand each frame
(FB-016); one of them was 2D first and sat at the wrong depth in stereo. Its reticle is pushed 1.25 radii towards
the camera because nothing can be drawn over a model (FB-045): unpushed, it showed whole at 35 units, half at 22
and not at all at 16. Its scenery grows from nothing over the last 90 m because there is no fog (FB-024). Things
that pass the camera shrink before the near plane, because the plane cuts them into slices. Its lights darken
bright backgrounds because there is no additive blending. Its sky is an inverted sphere of scale 900 that follows
the camera inside a far plane of 1,000 (FB-011). And for a grey world in slow motion it ships grey copies of 8
textures and 16 models, 2.58 MB, because a draw's colour can only be multiplied (FB-054). After this spec each of
these is an option of a draw, a material or the screen's lighting.

## User stories

- As a game developer, I want to draw a texture at a point of the 3D world, facing the camera, with one call, so
  that markers, halos, sparks and pickups need no mesh and no rotation maths, and sit at the right depth in stereo.
- As a game developer, I want many small billboards of one texture to cost about what one draw costs, so that
  bullets and sparks do not eat the draw budget.
- As a game developer, I want lights, jets and explosions to add their colour to what is behind them, so that they
  glow over a bright planet instead of dimming it.
- As a game developer, I want a marker that nothing hides, at its real depth, so that a lock-on reticle is always
  visible and still correct in 3D.
- As a game developer, I want far things to fade into the background colour instead of popping in, so that I can
  keep the far plane close on a slow console.
- As a game developer, I want things that come at the camera to fade out instead of being sliced by the near
  plane, so that close passes look intended.
- As a game developer, I want to drain the colour from the world for an effect while my ship keeps its colours,
  so that slow motion or a memory scene needs no second set of assets.
- As a game developer, I want a sky that stays behind everything and never comes closer, so that I draw it once
  without sizing it against the far plane.

## Functional requirements

### Billboards

- **FR-1 A quad primitive.** `make_quad` makes a one-sided or two-sided textured rectangle facing the viewer (in
  the mesh's own space), with a texture region, beside today's `make_plane`.
- **FR-2 A billboard draw.** One call records a camera-facing quad at a world position: a texture (or a material)
  and a region of it, a size in world units, a tint, a rotation about the view axis and a pivot. It is an ordinary
  3D draw: sorted, culled, counted and limited like the others, in the group its material's alpha mode puts it.
  The game creates no mesh for it. (Both a draw call and a helper beside `make_quad`: Q1.)
- **FR-3 Facing modes.** *Screen-aligned* (parallel to the picture: markers, halos, sparks) and *axis-locked* (it
  turns only about a given world axis: flames, trees, beams). In stereo both eyes use the centre camera's
  orientation, so a billboard is flat at the depth of its position.
- **FR-4 A size in pixels.** Optionally the size is given in screen pixels: the billboard keeps that size on the
  screen at any distance, while its depth (and so its stereo parallax and its place in the depth order) stays that
  of its world position.
- **FR-5 Batches.** Consecutive billboards with the same material are submitted to the GPU together, so that N of
  them cost far less than N separate draws. The stats report the **submissions**: what the GPU received, one per
  batch, the same count [spec 038](../038-measuring-a-frame/spec.md) FR-10 gives one per drawn submesh (the
  field's name is the plan's). Batching is in this spec (Q2).

### Blending and depth

- **FR-6 Additive blending.** A material can add its colour (scaled by its alpha) to what is behind it. Additive
  draws are drawn with the blended group, depth tested, not depth written. (Additive only: Q6.)
- **FR-7 Over everything.** A per-draw option makes a draw ignore the depth test: it is drawn after the rest of
  the 3D pass, in call order among such draws, and is hidden by nothing in 3D. It keeps its world position, so
  its size, perspective and stereo parallax are unchanged. 2D layers above the world layer still cover it. Its
  order against blended draws and among several markers: Q8 (after every other 3D draw, in call order). [Spec 041](../041-stereo-comfort/spec.md)
  FR-6 offers the other way to mark a 3D target, a 2D draw at the target's depth: this one is a 3D draw (sized in
  the world or in pixels, counted in the 3D budget, lit or tinted like a billboard), that one a 2D draw (sharp
  pixels, the 2D budget, always over the world). Which of the two the guides teach for a reticle is that spec's
  Q11.

### Fades

- **FR-8 Fog.** A screen's 3D settings gain a fog: a colour and a start and end distance from the camera. Surfaces
  between the two are mixed towards the fog colour, fully fogged at the end, for lit and unlit materials, without
  making an opaque material blended (so no sorting cost). A material can opt out (a sky, a marker). Off by default.
  (How the console does it, where the setting lives and the tolerance: Q3.)
- **FR-9 Fading out by distance.** A draw with a blended or additive material can fade its alpha between two
  distances from the camera, so that the far end of a repeating effect (streaks, rain) disappears instead of
  popping.
- **FR-10 Fading out near the camera.** A draw can fade out over a distance range in front of the near plane
  instead of being cut by it. How an opaque surface fades: Q4 (it is drawn in the blended group while it can
  fade); the requirement is that a piece of a large opaque mesh that reaches the near range fades where it is close
  and stays solid elsewhere.

### Colour

- **FR-11 Saturation.** A draw has a saturation factor from 0 to 1: 1 leaves its colours, 0 gives greys of the
  same brightness, values between mix the two, after lighting. A screen-wide factor with a per-draw override
  gives "the world grey, the ship in colour" in two lines. (Both, and how the console does it: Q5.)

### Background

- **FR-12 At infinity.** A draw can be marked as background: it is drawn before the rest of the 3D pass, follows
  the camera's position (only the camera's rotation moves it on the screen), is never cut by the far plane, never
  hides another 3D draw and, in stereo, sits at the parallax of infinity. The mesh is the game's (a sphere, a box,
  a few quads). (An option of a draw: Q7.)

### All of it

- **FR-13 The same picture.** Each feature is drawn by the simulator's rasteriser and by the 3DS backend, and the
  two agree at probed pixels within a documented tolerance. Everything a game can read back (`to_screen`, stats)
  gives the same bits on both.
- **FR-14 Off costs nothing.** With none of the options used, a frame records, submits and draws exactly as today:
  the goldens of `examples/models` (`A3BF4EDF`, stereo `B3550D40`) do not change.
- **FR-15 Checked.** Invalid values (a negative size, a fog whose end is not past its start, a non-finite factor)
  assert in Debug and Development and are ignored in Release, like the existing 3D calls. Nothing allocates in a
  frame.
- **FR-16 Measured.** The cost of each feature on the Old 3DS (fog on a full screen, a batch of billboards, an
  additive full-screen quad, saturation on every draw, a background sphere) is measured and written in the 3D
  page's "Costs", each number with the bench case of `examples/models` that gives it and its date (spec 038
  FR-16's rule, kept here whether or not that spec is built first).

## Acceptance criteria

- **AC-1** (FR-1 – FR-4) Unit tests on the recorded draw list: for a set of camera rotations a screen-aligned
  billboard's normal points at the camera's view axis and an axis-locked one keeps its axis; a billboard of
  16 pixels measures 16 pixels through `to_screen` at three distances; its per-eye `to_screen` equals that of a
  point at its position. A `make_quad` mesh has two triangles, the texture coordinates of the region asked for,
  and is culled from behind when one-sided and not when two-sided. A billboard outside the view is counted as
  culled, one past `max_draws_3d` as dropped, and the recorded quad carries the region, the tint, the rotation
  about the view axis and the pivot it was given.
- **AC-2** (FR-5) A test draws 16 billboards of one material and 16 of alternating materials: the stats report 1
  and 16 submissions.
- **AC-3** (FR-6) A simulator pixel test: an additive red quad over a blue one gives magenta where they overlap,
  whichever is drawn first; a blended red one gives red.
- **AC-4** (FR-7) A pixel test: a small marker at the centre of a larger opaque sphere is visible with the option
  and hidden without; in stereo its two eye pictures differ by the parallax of its world depth. Of two such
  markers that overlap, the one drawn later is on top, whichever is nearer.
- **AC-5** (FR-8 – FR-10) Pixel tests probe a flat surface at three distances: before the fog's start its own
  colour, at the middle the mix, past the end the fog colour; a blended streak is invisible past its fade's end;
  a plane crossing the near range is transparent at its near edge and solid at its far edge. A surface whose
  material opts out keeps its own colour past the fog's end; with fog on, an opaque draw is still recorded in the
  opaque group (the draw list's order and the blended count are those without fog).
- **AC-6** (FR-11) A pixel test: a pure blue lit surface at saturation 0 is a grey of blue's brightness; at 1 it is
  unchanged; with the screen factor 0 and one draw overriding to 1, that draw keeps its colour.
- **AC-7** (FR-12) Tests: moving the camera without turning it leaves the background's `to_screen` unchanged; a
  background sphere of radius 1 is not cut with a far plane of 100, and neither is one of radius 10,000; an
  object 50 units away, farther than the radius-1 sphere's surface, is still drawn over it; in stereo the
  background's two eye pictures differ by the parallax of infinity, whatever the mesh's size.
- **AC-8** (FR-13, FR-14) `examples/models` gains a "presentation" page and `tests/presentation.nnhs`: probe pixels
  for each feature pass in the simulator and on the console within the tolerance; the existing check and stereo
  scripts still give `A3BF4EDF` and `B3550D40`.
- **AC-9** Screenshots `MODELS_SHOT=billboards|additive|overlay|fog|nearfade|grey|sky` in the simulator; the
  maintainer judges the same pages on the console, mono and stereo, yes or no.
- **AC-10** (console, FR-16) On the Old 3DS XL in stereo, as targets to be replaced by budgets from the run: 64
  billboards of one texture cost under 0.5 ms (the first game measured 16 separate small draws at 1.00 ms and the
  same 16 in two meshes at 0.25 ms); fog on a full-screen scene adds under 0.3 ms; a background sphere costs no
  more than the same sphere drawn normally; 60 Hz holds on the page that uses everything.
- **AC-11** `docs/api/gfx3d.md` and `mesh.md` document each option with its cost; `docs/guides/models.md` gains
  the patterns (a reticle, a halo, a sky, fog matched to the clear colour).
- **AC-12** (FR-15) A test passes each invalid value (a negative size, a fog end before its start, a non-finite
  factor) and sees the assert and no recorded draw; the tests' allocation counter reads 0 over a frame that uses
  every option.

## Non-goals

- **Particles in the 3D pass.** The first game measured the 2D emitter for its speed dust and built one mesh
  instead. Batched billboards (FR-5) are the piece a 3D emitter would stand on; the emitter itself is not proposed
  yet (one game's need so far).
- Cube-map skyboxes, environment maps, shadows, decals, custom shaders.
- Post-processing of the whole picture (bloom, blur, colour grading), and saturation for 2D draws.
- Blend modes beyond additive (open question Q6), per-pixel fog shapes (height fog), depth bias.
- 3D on the bottom screen.
- Stereo comfort limits and 2D at a depth: spec 041.

## Constraints

- **I**: one API on the PC and the 3DS, no platform `#ifdef` in public headers; every feature is implemented by
  both the simulator's rasteriser and the 3DS backend before it is done.
- **II**: the evidence is from an Old 3DS XL in stereo. A small draw costs about 0.06 ms, so 16 one-draw bullets
  cost 1.00 ms and the same 16 in two meshes 0.25 ms; the sky workaround costs 2 draws and 752 triangles; fill
  dominates the frame (a planet filling the screen 1.50 ms in one draw, the second eye 3.50 ms), so features that
  add pixels (additive quads, fades that keep more on screen) must be measured there. The grey copies cost 2.58 MB
  of the 32 MB linear heap. In the boss fight, 120 to 135 of 3,388 frames would have shown a slice at the near
  plane without the game's shrink.
- **III**: no new include in the 3D headers; the 3DS shader changes keep the clean build inside its budget.
- **V**: no exceptions, no RTTI, no heap allocation per frame, no `virtual` per draw; options are plain members
  with defaults.
- **VI**: orientation, sizes, order and batching are pure logic over the draw list, tested first; pixels are
  verified by simulator pixel tests, console probes and the maintainer's eye.
- **VIII**: header comments, the API pages, the guide and the example page ship with the code.
- **XI**: each option is independent and off by default; a 2D game still links no 3D code.
- **XII (stability)**: everything lands in `<nnh/gfx3d.hpp>` and `<nnh/mesh.hpp>`, which are **experimental**; the
  additions are experimental too and are listed under `### Experimental` in the changelog. No stable header
  changes.

## Open questions

- [x] **Q1 Billboards: a draw call, a helper, or both.** `draw_billboard` with an engine-owned quad (FR-2), only
  `make_quad` plus a "rotation that faces the camera" helper, or both? Recommendation: both.
  **Decided (2026-12-07, delegated by the maintainer):** as recommended, both: `gfx3d::draw_billboard(screen,
  Billboard, options)` (FR-2 – FR-5; the engine writes the quads) and `make_quad(QuadDesc, material)` with
  `gfx3d::facing_rotation(camera, position, facing, axis)` for a game that wants its own mesh (a lit, shaped quad).
  The engine's quads need a per-frame capacity, reserved at load time by `gfx3d::reserve_billboards(n)` (an
  allocation like `create_mesh`), not by a new `AppConfig` member: the spec changes no stable header (XII). Why: the
  recommendation; the reservation keeps `<nnh/app.hpp>` untouched and costs a 3D game without billboards nothing.
- [x] **Q2 Batching (FR-5)** in this spec, or after a console measurement shows what it saves?
  **Decided (2026-12-07, delegated by the maintainer):** in this spec. Consecutive billboards (in submission order)
  with the same material, group and fades become one submission: their quads are written into a per-frame vertex
  buffer and drawn as one index range. Why: the measurement exists (the first game: 16 small draws 1.00 ms, the same
  in two meshes 0.25 ms), and an unbatched billboard would repeat the cost FB-016 reported.
- [x] **Q3 Fog on the console.** The GPU's own fog or a per-vertex factor in the shader; where the setting lives
  (with the lights, or its own call); and the tolerance between the simulator and the console.
  **Decided (2026-12-07, delegated by the maintainer):** its own call, `gfx3d::set_fog(screen, Fog3D)`, beside
  `set_lighting`; the distance is the depth along the camera's view axis (what `ScreenPoint::depth` reports), linear
  from `start` to `end`. On the console, the GPU's own fog unit with a 128-entry table that the engine computes once
  per change and shares with the simulator, so both read the same numbers; the pass draws with the GPU's linear
  depth mode (W-buffer) while fog is on, because the default depth's table index crowds every distance past a few
  units into the first entry. Tolerance ±8 per channel (proposed; the console run confirms it). This needs a
  console spike (the table's index and the W-buffer under the engine's reversed depth test): the measured fallback,
  kept in the plan, is a per-vertex factor sampled from a small ramp texture on the second texture unit. Fog is
  **part B**, built after the spike. Why: the fog unit adds no shader instructions and no combiner stage; the shared
  table makes the two pictures agree by construction.
- [x] **Q4 The near fade for opaque surfaces.** A dither pattern that drops pixels (no sorting, visible pattern),
  switching the draw to blended while it is in the near range, or only a per-object factor the game applies (what
  the first game did by shrinking)? Needs a console spike; the stereo spec depends on the answer.
  **Decided (2026-12-07, delegated by the maintainer):** switching to blended. A fade (near, FR-10, or by distance,
  FR-9) is an alpha factor computed per vertex from its view depth, in the console's vertex shader and in the
  simulator's vertex stage alike; a draw whose bounding sphere reaches a fade's range this frame is drawn in the
  blended group (sorted, no depth write) and otherwise exactly as before. The factor is linear between vertices, so a
  large mesh that crosses the near range needs vertices about the fade's length apart (`make_plane` subdivisions;
  the guide says so). Built in **part A**; the console spike (`presentation.nnhs`, the `nearfade` page: its look
  and its cost) was run on the console (2026-12-08, the `nearfade` page; its look is the maintainer's yes/no), and a dither pattern stays the fallback if the blended look fails it.
  Why: no new GPU feature, identical on both systems, and spec 041's comfort limit can rely on it now.
- [x] **Q5 Saturation.** Per draw, per screen with a per-draw override, or both; and is "mix towards a colour" (a
  white flash on a hit) wanted as a sibling option while the same shader stage is open? Like Q3 and Q4 this
  needs a console spike before the plan: the factor acts after lighting and texturing, per draw, beside fog, and
  the plan must show the console's GPU can do all of them in one draw.
  **Decided (2026-12-07, delegated by the maintainer):** both: a screen factor (`gfx3d::set_saturation`) and a
  per-draw override (`DrawOptions3D::saturation`, −1 = the screen's). The grey is the Rec. 601 brightness in whole
  steps (77, 150, 29)/256. On the console it takes the three combiner stages after lighting (scale to half, a dot
  product with the weights, a mix with the lit colour kept in the combiner buffer): six stages in all, so "mix
  towards a colour" has no stage left and is **not** added (a hit flash stays a tint or an additive draw). Fog is
  the fog unit's, after the combiners, so all three fit one draw. Saturation is **part B**, built after its console
  spike (the stage plan on the PICA200, ±8 per channel); the plan keeps the fallback (the dot product on the
  unscaled colour, which loses the darkest greys). Why: FR-11 asks for both in two lines; the stage count rules out
  the flash.
- [x] **Q6 Blend modes.** Additive only, or also multiply (shadows, tinted glass)?
  **Decided (2026-12-07, delegated by the maintainer):** additive only, as `AlphaMode::Add` (a fourth value; the
  model converter never produces it). Why: the smallest choice that satisfies FR-6; multiply has no measured need.
- [x] **Q7 The background.** A flag on a draw (FR-12), or a per-screen "background mesh" setting?
  **Decided (2026-12-07, delegated by the maintainer):** an option of a draw: `DrawOptions3D::group =
  DrawGroup3D::Background` (the same enum gives FR-7's `Overlay`; `World` is the default). A background draw's
  model is relative to the camera's position, its view is the camera's rotation alone (per eye: the parallax of
  infinity), and the engine scales it about the eye so it fits between the planes, which leaves its picture
  unchanged. Built in **part A**. Why: the game keeps one draw call and any mesh; several background pieces (a sky
  and a sun) need no second setting.
- [x] **Q8 The overlay's order** against blended draws and whether "over everything" also needs "over everything
  but closer overlays" (several markers).
  **Decided (2026-12-07, delegated by the maintainer):** after every other 3D draw, opaque and blended, in call
  order, with no depth test and no depth write; no "but closer overlays" (AC-4: the later one is on top). Why: the
  smallest rule AC-4 states; a game that wants depth among markers sorts its own calls.
- [x] **Q9 One part or two.** Part A (billboards, additive, overlay: draw-list work) and part B (fog, near fade,
  saturation, background: shader work on the 3DS), each with its console run?
  **Decided (2026-12-07, delegated by the maintainer):** two parts, cut by console risk rather than by kind: **part
  A** = FR-1 – FR-7, FR-9, FR-10 and FR-12 (with FR-13 – FR-16 for them): draw-list work, one vertex-shader factor
  and depth state, built now on both systems; **part B** = FR-8 (fog) and FR-11 (saturation): fixed-function GPU
  state whose path a console spike picks first. Each part has its console run. Why: part A needs no unknown of the
  PICA200, and spec 041 (next in the chain) needs the near fade now.
- [x] **Q10 How the options combine.** Each option is specified alone. The plan needs the table: is a draw "over
  everything" fogged, faded near the camera, held by spec 041's comfort limit? Is a background draw fogged or
  desaturated by the screen's factor? Does a billboard sized in pixels fade by distance? Proposed default: every
  option applies unless a draw or its material opts out, and a background draw takes neither fog nor a fade.
  **Decided (2026-12-07, delegated by the maintainer):** the proposed default, as the plan's table: every option
  applies to world, overlay and billboard draws (a billboard sized in pixels fades by its world depth) unless the
  draw or its material opts out (`Material3D::fog = false`); a background draw takes neither fog nor a fade (a fade
  on it asserts and is ignored), is never culled, and takes the screen's saturation or its own. Spec 041's comfort
  limit is that spec's to apply (its plan); a background sits at infinity and never stands out of the screen. Why:
  the proposal; it makes "a reticle that is never fogged" one material flag.

## For the maintainer

Decisions taken for you that you may want to look at again (all of it is in the experimental 3D headers, so each is
cheap to change):

1. **Two parts** (Q9): part A (billboards, batches, additive, overlay, fades, background) now; **fog and saturation
   wait for their console spikes** (part B). Say so if you would rather have them built blind first.
2. **The billboard capacity is a call, `gfx3d::reserve_billboards(n)`**, not an `AppConfig` member (Q1), so no
   stable header changes.
3. **The near fade turns a draw blended while it can fade** (Q4): no depth write for that draw in those frames, and
   the fade is per vertex (large meshes need vertices about the fade's length apart).
4. **No "mix towards a colour"** next to saturation (Q5): the console has no combiner stage left for it.
5. **Overlays are in call order, nothing else** (Q8), and **overlays are fogged unless their material opts out**
   (Q10).
6. **AC-10 on the console (2026-12-08, `presentation_bench.nnhs`)**: 64 billboards of one texture are one submission,
   2.35 ms of submit time cheaper than 64 separate quads in stereo; the background sphere costs 0.02–0.04 ms more than
   a normal one; the page that uses everything misses 23 of 600 slots in mono and 81 in stereo
   ([gfx3d.md, Costs](../../docs/api/gfx3d.md#costs)). The targets (64 billboards < 0.5 ms, the background no dearer,
   60 Hz on the pages) are not all met: **your call** (budgets from these numbers, or work on the pages first). The
   part B spikes (fog, saturation) were not run yet.
