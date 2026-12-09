# Spec 041: Stereo comfort and depth for 2D

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open questions); the thirteen open questions decided under that delegation when the plan was written (2026-12-08): [plan](plan.md), [tasks](tasks.md), decisions D66 and D67; **part A implemented, console and Linux checks passed** (built 2026-12-08; console on the Old 3DS XL 2026-12-08 and 2026-12-09, self-check `84ADFF09`; AC-9's readout cost over its target, the measured numbers accepted as budgets by the maintainer, 2026-12-09;
[reviewed](../../docs/reviews/2026-12-08-spec-041.md) and checked on Linux the same day)
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 026](../026-3d-foundation/spec.md) part b (stereo: the slider, per-eye drawing, `StereoSettings`,
the per-eye `to_screen`, eye screenshots), [spec 004](../004-2d-graphics/spec.md) (2D layers),
[spec 013](../013-console-remote/spec.md) (`.nnhs` `screenshot ... eyes` and `slider`). Works with
[spec 040](../040-3d-presentation/spec.md) (the fade before the near plane), [spec 028](../028-ui-widgets/spec.md)
(a UI on a layer with a depth) and [spec 030](../030-live-values/spec.md) (the overlay) without needing them. One
part uses spec 040: the comfort limit (FR-9) fades with that spec's near fade (its Q4 was decided for a per-vertex
factor that turns a draw blended, built in its part A), so this spec is built on top of spec 040.
Source: the game-gaps study,
[S7](../../docs/plans/2026-12-07-game-gaps.md#s7-stereo-comfort-and-depth-for-2d) (entries G-28 – G-31, G-38; the
first game's feedback entries FB-016, FB-033, FB-034, FB-035). Optional for games (constitution XI).

## Problem and goal

The 3DS's top screen shows depth, and NNHGE's stereo gives a game two numbers for it: where the screen plane lies
(the focal distance) and how strong the effect is. Everything else that makes stereo comfortable is left to the
game. The first game on the engine, a rail shooter with the camera behind the ship, paid about three hours and
416 lines for it (FB-033, its highest-rated gap that is a missing feature). With the focal plane on the ship, as
the docs advise, a shot that misses the ship passes between it and the camera and grows without limit in front of
the screen: 34 px of separation at one unit from the camera, where the far background has 10. The HUD, always at
screen depth, is drawn over it; in the boss fight 7 to 8 % of frames had something in front of the screen under
the HUD. The game derived the parallax formula by hand (FB-034), raised the near plane with the slider so nothing
stands more than 8 px in front, shrank objects at that cut, wrote a probe to find what was left under the HUD, and
moved a halo and its reticle from 2D into 3D only to give them a depth (FB-016). After this spec a game **places
2D at a depth**, **asks the parallax of a depth in pixels** (and the reverse), **sets a limit the engine keeps**,
**reads the worst case of a frame**, and gets **anaglyph pictures from its test scripts**.

## User stories

- As a game developer, I want my HUD to sit slightly in front of or behind the screen, so that it does not cut
  through things that come out of the screen.
- As a game developer, I want a 2D marker, name tag or reticle drawn over a 3D object to have that object's depth,
  so that my eyes do not fight between the two.
- As a game developer, I want a function that tells me how many pixels apart a depth is between the eyes, and
  which depth has a given separation, so that I set limits in what the player feels and not in world units.
- As a game developer, I want to say "nothing more than 8 px in front of the screen" once and have the engine keep
  it at every slider position, so that I do not move planes and shrink objects by hand.
- As a game developer, I want to see, while developing, the largest pop-out and the deepest point of the last
  frame and whether my HUD covers something in front of the screen, so that I find discomfort without wearing my
  eyes out.
- As a game developer, I want my test scripts to save an anaglyph of the frames they capture, so that I can check
  depth on any monitor with paper glasses, from a console run too.

## Functional requirements

### The numbers of stereo

- **FR-1 Parallax of a depth.** A pure function gives the horizontal separation between the two eyes' pictures, in
  pixels, of a point at a view depth, for a camera and a slider value: positive behind the screen, negative in
  front, 0 on the focal plane. It agrees exactly with the difference of the per-eye `to_screen` for a point on the
  view axis.
- **FR-2 Depth of a parallax.** The inverse: the view depth whose separation is a given number of pixels (and
  "none" where no depth has it, for example beyond infinity's separation).
- **FR-3 Small camera helpers.** For a camera: the view depth of a world point; how many pixels one world unit
  covers at a depth; the width and height of the visible area at a depth. And one that sets a camera's focal
  distance and strength from intent: "this depth at the screen, infinity at no more than N px".
- **FR-4 The same bits.** FR-1 to FR-3 are pure and give the same bits on the PC and the 3DS, without `nnh::init()`
  (usable in a game's host tests, as the per-eye `to_screen` is).

### 2D at a depth

- **FR-5 A layer with a depth.** A 2D layer of the top screen can be given a stereo offset, stated as a parallax
  in pixels at slider 1 or as a view depth of the screen's 3D camera. In stereo frames, everything drawn on that
  layer (sprites, text, shapes, tile layers, particles, a UI) is shifted horizontally by half the parallax, one
  way in each eye. The default is 0: screen depth, as today. (Pixels, a view depth, or both: open question Q2.)
- **FR-6 A draw with a depth.** A single 2D draw can carry its own offset, overriding its layer's. With the depth
  that `to_screen` reports for a world point, a sprite drawn at that point's pixel appears at the point's depth.
  [Spec 040](../040-3d-presentation/spec.md) FR-7 marks a 3D target the other way, with a 3D draw over
  everything; the two are compared there, and which one the guides teach is open question Q11.
- **FR-7 Follows the slider.** The offset scales with the slider like the 3D picture. When a frame draws one
  picture (slider 0, a system without stereo, an orthographic camera, stereo disabled, no 3D draws), offsets do
  nothing and the frame is identical to today's.
- **FR-8 Sharp pixels, one budget.** The two eyes' shifts are whole pixels by a documented rounding rule (open
  question Q3), so pixel art and text stay sharp. 2D budgets (draws, tiles, particles) are still spent once per
  frame, not per eye. The debug overlay stays at screen depth.

### A comfort limit

- **FR-9 A limit the engine keeps.** A camera's stereo settings gain a comfort limit: the largest separation, in
  pixels at the current slider, that anything drawn in 3D may have **in front of** the screen (and optionally
  behind it). With a limit set, no pixel of the 3D pass exceeds it. How the engine achieves that (fading out what
  would exceed it with spec 040's near fade, cutting it, or reducing the eye separation for the frame) is open
  question Q1; the game's code does not change with the method. Whether the limit also holds 2D drawn at a depth
  (FR-5, FR-6) and spec 040's draws over everything is open question Q12.
- **FR-10 Mono is untouched.** At slider 0 the limit changes nothing: the mono picture is the picture without a
  limit. The depth at which the limit starts to act, for the current slider, can be queried (a game may despawn
  or steer things there).
- **FR-11 Off by default.** Without a limit, stereo behaves as today (open question Q8).

### Seeing the worst case

- **FR-12 A frame's extremes.** In Debug and Development, the 3D stats report the most negative and the most
  positive parallax among the things drawn in 3D last frame, at the current slider, and which draws they were
  (by order in the frame). The estimate is conservative and cheap (from each draw's bounds).
- **FR-13 Under the HUD.** The game can declare a few screen rectangles as "2D at screen depth here" (its HUD
  zones). The stats then also report the largest pop-out under a zone, and count frames in which it exceeded a
  threshold. Nothing is drawn or changed by declaring zones. (In the engine, or left to the game: open question
  Q5.)
- **FR-14 On the overlay and in logs.** The debug overlay shows FR-12 and FR-13; a game can read them and log them,
  so a `.nnhs` script can assert them on the console with nobody looking at the screen.

### Pictures from scripts

- **FR-15 Anaglyph and side by side.** `screenshot NAME eyes` in a `.nnhs` script can also save a red/cyan
  **anaglyph** of the top screen and a **side-by-side** pair, built by `nnh` on the PC from the two eye pictures,
  for simulator and console runs alike. (Which pairs, the file names, always or on request: open question Q7.)
- **FR-16 Seeing an eye under `nnh run --pc`.** A simulator run driven by `nnh` can show the right eye or the
  anaglyph in its window, as a direct run can.

### All of it

- **FR-17 No cost when unused.** A game that sets no offset, no limit and no zones records and draws exactly as
  today: the stereo golden of `examples/models` (`B3550D40`) and every 2D golden are unchanged. Nothing allocates
  in a frame. In Release, FR-12 to FR-14 cost nothing: their calls compile and do nothing, the readout's values
  read zero and nothing is computed or shown (as spec 030's calls are empty there), so a game does not wrap them
  in a build check.

## Acceptance criteria

- **AC-1** (FR-1 – FR-4) Unit tests over a grid of cameras, depths and slider values: the parallax equals the
  per-eye `to_screen` difference; the inverse round-trips; at the defaults and a 60° view, infinity is the "about
  10 px" the docs state, now as an exact tested number; the helpers match `to_screen` on points at the edges of
  the visible area. The tests run without `nnh::init()`. A separation larger than infinity's answers "none";
  after the intent helper is asked for "depth 6 at the screen, infinity at no more than 8 px", the parallax of
  depth 6 is 0 and that of a very far point is at most 8 px.
- **AC-2** (FR-5, FR-7, FR-8) Tests on recorded draws: with a layer at 6 px and slider 1, the left and right eye
  lists place the layer's sprite, text, shape and tile batch 6 px apart and the other layers identically; at
  slider 0.5, 3 px; at slider 0 there is one list, equal to today's. With an odd parallax (5 px) the two shifts
  are the whole pixels the documented rule gives. The 2D stats count the layer's draws, tiles and particles once
  for the frame, and the debug overlay's draws are at the same place in both eyes.
- **AC-3** (FR-6) A test draws a sprite at a world point's pixel with that point's depth: in each eye the sprite's
  position is within 1.25 px of that eye's `to_screen` of the point (½ px from snapping the position to a whole pixel,
  ¾ px from the odd pixel Q3 gives the right eye), and the separation of the two eyes' sprites is within ½ px of the
  separation of the two eyes' `to_screen`. *Decided by the maintainer (2026-12-09)*, after
  [review](../../docs/reviews/2026-12-08-spec-041.md) nit N3: the words before said "within one pixel".
- **AC-4** (FR-9, FR-10) With a limit of 8 px, a sphere moved towards the camera in steps: FR-12 never reports a
  pop-out beyond 8 px at slider 1 or 0.5, and simulator pixel probes show nothing of it nearer than the limit's
  depth; at slider 0 every frame equals the frame without a limit. The queried depth at which the limit starts to
  act is never nearer than the depth whose parallax (FR-1) is −8 px at that slider, and changes with the slider
  as FR-2 says. With the optional limit behind the screen set to 6 px, a far object is never reported beyond
  6 px.
- **AC-5** (FR-12, FR-13) A test scene with known depths reports the expected extremes and draw indices; with a
  zone over the nearest object the "under a zone" value equals its pop-out, and without overlap it reads none;
  over 100 frames of which 7 put the object past the threshold under the zone, the count reads 7. A program that
  calls the readout and declares zones builds in the Release presets and reads zeros (FR-17).
- **AC-6** (FR-15) A simulator script with `slider 1` and the new screenshot option writes the two eye PNGs, an
  anaglyph whose red channel is the left eye's and whose green and blue are the right eye's, and a side-by-side
  PNG of twice the width. The same script on the console writes the same four files. (FR-16) A run under
  `nnh run --pc` asked for the right eye or the anaglyph shows it in the window (a captured picture of each).
- **AC-7** (FR-11, FR-17) `examples/models/tests/stereo.nnhs` still gives `B3550D40`; the 2D examples' check scripts
  give their goldens; a camera without a limit draws as today.
- **AC-8** (FR-14) `examples/models` gains a stereo-comfort page: a HUD on a layer in front of the screen, a 2D
  reticle at its target's depth, objects flying past the camera under a comfort limit, the readout on the overlay
  (a screenshot of it). The example logs the readout's values, and a script asserts those lines in the simulator
  and on the console.
- **AC-9** (console) On the Old 3DS XL, with the maintainer: at the slider's middle and maximum the page is
  comfortable (yes or no for each of: the HUD in front, the reticle on its target, objects passing the camera).
  2D at a depth adds no submission and no measurable frame time; the readout costs under 0.05 ms for 64 draws in
  a Development build (targets; budgets set from the run). The numbers written in the docs name the page's bench
  case and its date (spec 038 FR-16's rule, kept here whether or not that spec is built first).
- **AC-10** `docs/api/gfx3d.md` ("Stereo") gains the formula and the functions, `gfx.md` the layer and draw
  offsets, the testing guide and `docs/guides/nnh-tool.md` the screenshot options; a short "comfortable stereo"
  section collects the rules (where to put the focal plane, a limit, the HUD's depth).

## Non-goals

- Depth per pixel for 2D, or automatic depth for a 2D game's layers (see open question Q4 for layered 2D games).
- Deciding where a game's HUD sits or how its stereo changes along a level: those numbers are the game's.
- The fade itself that hides what comes too close: spec 040 (this spec asks for it through the limit).
- Eye tracking of newer consoles, or simulating the lenticular screen.
- 3D or stereo on the bottom screen.
- Changing the default look of stereo for existing games.

## Constraints

- **I**: one API on the PC and the 3DS; the simulator draws both eyes with the same offsets and limits; no
  platform `#ifdef` in public headers.
- **II**: evidence from the first game on an Old 3DS XL and in the simulator. Default settings, slider at maximum:
  a point one unit from the camera is 34 px in front of the screen while infinity is 10 px behind it. The game's
  rule was 8 px in front at most (1.5 px in the boss fight, with the ship 2.6 px behind the screen); the cut that
  kept it fell 1.5 to 2.4 units before the camera. Something stood in front of the screen under a HUD zone in 7 to
  8 % of the boss fight's frames. The game's derived formula, `slider × strength × (120 / tan(fov_y / 2)) ×
  (1 / focal − 1 / depth)` for the 400 × 240 top screen, matched the engine's per-eye projection within 0.1 %.
  The second eye already costs 3.50 ms in the heaviest scene: nothing here may add a pass.
- **III**: no new include in public headers; `nnh` composes pictures with what it already has.
- **V**: no exceptions, no RTTI, no heap allocation per frame; the readout is fixed-size.
- **VI**: the formulas, offsets, rounding and the readout are pure logic, tested first; comfort itself is judged
  on the console by a person, with yes-or-no questions.
- **VIII**: header comments, the API pages, the guide section and the example page ship with the code.
- **XI**: each part is optional; a 2D game still links no 3D code. An offset stated in pixels needs nothing from
  3D. One stated as a view depth of the 3D camera does: that form lives with the 3D API, wherever Q9 puts the
  pixel form, so that `<nnh/gfx.hpp>` never needs `Camera3D` (articles III and XI).
- **XII (stability)**: the functions, the limit and the readout live in `<nnh/gfx3d.hpp>`, already
  **experimental**. The layer and draw offsets touch `<nnh/gfx.hpp>`, a stable header: additive (new functions, a
  trailing member with a default) and **born experimental** (the header becomes "stable with experimental
  parts"), unless they are placed in the 3D header (open question Q9). The `.nnhs` screenshot option and the
  `nnh run` option of FR-16 are additive and **stable from the release that ships them**: the stability page has
  an experimental class for parts of headers only (open question Q13).

## Open questions

Every question below was decided on 2026-12-07's delegation while the plan was written; the plan
([plan.md](plan.md)) carries the design, and [the list at the end](#for-the-maintainer) collects the answers worth a
second look.

- [x] **Q1 How the limit is kept.** Fade out what would exceed it (needs spec 040's near fade), cut it at a plane
  (what the first game did; a hard edge), or shrink the eye separation while something is close (the whole
  picture's depth then changes over time)? Recommendation: the fade, with the cut as a fallback; decide after
  spec 040's Q4.
  **Decided (2026-12-07, delegated by the maintainer):** the fade **and** the cut together, as one mechanism. In a
  stereo frame with `max_pop_out` set, the engine computes the *comfort depth* (the view depth whose parallax is
  −limit at the current slider, FR-10); every world and overlay draw (billboards included) gets spec 040's near fade
  pair moved out to that depth (alpha 0 at it, 1 where the parallax is `comfort_fade` pixels milder), and each eye's
  projection uses the comfort depth as its near plane, so nothing nearer is drawn at all. The fade gives the soft
  look; the cut makes "no pixel past the limit" hold even for a large triangle whose per-vertex fade cannot reach
  zero inside it. Spec 040's Q4 is decided (per-vertex, blended while it can bite) and built, so nothing waits. The
  separation is never changed by the front limit. Why: the recommendation, with the fallback kept on all the time
  because it costs nothing (one matrix entry per eye) and turns a soft promise into the exact one FR-9 states.
- [x] **Q2 The unit of a 2D offset.** Pixels at slider 1, a view depth of the 3D camera, or both (FR-5 proposes
  both)?
  **Decided (2026-12-07, delegated by the maintainer):** both, in two places. Pixels at slider 1 (negative in front)
  are the base form, in a new small header that needs nothing from 3D (Q9); the depth form is a 3D call,
  `gfx3d::set_layer_depth(screen, layer, depth)`, resolved with the screen's camera when the frame ends (it follows a
  moving camera and the separation the limits leave). A single draw takes pixels only: a game turns a world point's
  depth into pixels with FR-1's function. Why: FR-5 as written; constraint XI keeps the depth form with the 3D API.
- [x] **Q3 Rounding.** Odd parallaxes cannot be split evenly in whole pixels: shift one eye more, or allow half
  pixels and accept soft text?
  **Decided (2026-12-07, delegated by the maintainer):** whole pixels. The parallax at the current slider is
  rounded to the nearest whole number `P` (halves away from zero); the left eye moves by `−floor(P / 2)` and the
  right eye by `P − floor(P / 2)`, so the separation is exactly `P` and the right eye takes the odd pixel (5 px:
  −2 and +3; −5 px: +3 and −2). Why: sharp pixel art and text are FR-8's point; the half-pixel error of the centre is
  invisible, a soft font is not.
- [x] **Q4 Stereo for a game with no 3D.** Today a frame without 3D draws is one picture. Should layers with
  offsets alone turn stereo on (a layered 2D game with depth, as many games of the console have)? It would be the
  only stereo a 2D game can get. Recommendation: yes, as a second part, with its own console run.
  **Decided (2026-12-07, delegated by the maintainer):** yes, as recommended, in **part B**: a frame with offsets and
  no 3D draws draws two pictures, without linking any 3D code (the eye selection moves to the 2D module's side of
  the contract). Part A keeps today's rule (stereo needs 3D draws), so its offsets act only in frames with 3D. Why:
  the recommendation; part B touches the 2D-only frame path every 2D game takes and deserves its own console run.
- [x] **Q5 Zones (FR-13).** In the engine, or left to the game with FR-12 as the only readout?
  **Decided (2026-12-07, delegated by the maintainer):** in the engine, Debug and Development only:
  `gfx3d::set_hud_zones(screen, zones, count, threshold)` with up to 4 rectangles in screen pixels; Release keeps
  the call and ignores it. Why: FR-13 and AC-5 ask for it; the first game wrote exactly this probe by hand, and the
  engine already has each draw's sphere when it culls.
- [x] **Q6 The readout's precision.** From each draw's bounding sphere (cheap, overestimates large meshes such as
  baked scenery), or finer?
  **Decided (2026-12-07, delegated by the maintainer):** the bounding sphere (for a billboard, its quad's sphere),
  as FR-12 says ("conservative and cheap"): the nearest and farthest depths of the sphere give the extremes; a
  zone overlap uses the sphere's screen rectangle at its nearest depth. A sphere that reaches the comfort cut is
  reported at the cut (what is drawn). The guide says that large scenery reads too near. Why: the smallest choice;
  a finer test would mean reading vertices every frame.
- [x] **Q7 Anaglyph details.** Red/cyan only, or other pairs; file names; and should every `eyes` screenshot write
  it, or only when asked?
  **Decided (2026-12-07, delegated by the maintainer):** red/cyan only, and only when asked: a new option
  `screenshot NAME anaglyph` writes what `eyes` writes (`…-top.png`, `…-bottom.png`, `…-top-right.png`) plus
  `…-top-anaglyph.png` (red = the left eye's red, green and blue = the right eye's) and `…-top-sbs.png` (left | right,
  800 × 240). `screenshot NAME eyes` is unchanged. Why: existing scripts keep their files; red/cyan matches the
  simulator's F8 view and the cheap glasses.
- [x] **Q8 A default limit.** Off (FR-11), or a default such as 8 px now that the headers are still experimental?
  **Decided (2026-12-07, delegated by the maintainer):** off, as FR-11 and AC-7 say (`max_pop_out = 0`). The guide
  recommends 8 px. Why: the stereo golden and every existing game's picture stay as they are.
- [x] **Q9 Where the 2D offsets live**: `<nnh/gfx.hpp>` (natural, but marks a stable header) or the 3D header.
  **Decided (2026-12-07, delegated by the maintainer):** neither: a new small **experimental** header
  `<nnh/stereo.hpp>` (it includes only `<nnh/gfx.hpp>`) holds the pixel form: a layer's parallax and a scope that
  gives the draws recorded inside it their own parallax (FR-6 without a new member in the stable option structs),
  and the pure whole-pixel split of Q3. `<nnh/gfx.hpp>` does not change. The depth form and everything that needs a
  camera are in `<nnh/gfx3d.hpp>`. Why: no stable header changes (XII), no 3D include for a 2D game (III, XI), and
  part B (Q4) gives 2D-only games stereo through the same header.
- [x] **Q10 The judgement.** Comfort can only be judged by the maintainer on the console. Which reference scenes
  and slider positions make the checklist of AC-9?
  **Decided (2026-12-07, delegated by the maintainer):** `examples/models`' new stereo-comfort page, at the slider's
  middle (0.5) and its maximum (1), with the limit at 8 px: three yes/no questions each (the HUD stands in front and
  is readable; the reticle sits on its target; the objects that fly past the camera never hurt), six answers in
  all, asked by `examples/models/tests/comfort.nnhs`. Why: AC-9's three questions on one page the script can reach.
- [x] **Q11 Two ways to mark a 3D target.** A 2D draw at the target's depth (FR-6) and spec 040's billboard drawn
  over everything (its FR-2 and FR-7) both answer the first game's reticle (FB-016). Keep both (they differ: 2D
  budget and sharp pixels against a 3D draw with a world size), or only one? If both, which one do the guides
  teach for a reticle?
  **Decided (2026-12-07, delegated by the maintainer):** keep both. The guides teach the 2D draw at the target's
  depth for a reticle and any marker of a fixed pixel size (sharp, the 2D budget, under the HUD's layer rules), and
  the overlay billboard for a marker that belongs to the world (it shrinks with distance, it is lit or fogged). Why:
  they differ in what the player sees; each has a case the other draws worse.
- [x] **Q12 What the limit and the readout cover.** FR-9 and FR-12 speak of "the 3D pass". Are 2D layers and draws
  at a depth (FR-5, FR-6) held by the limit and counted by the readout, or are they the game's own numbers (a
  game may then put a layer 20 px in front under a limit of 8)? And spec 040's draws over everything and
  billboards sized in pixels: limited like any 3D draw?
  **Decided (2026-12-07, delegated by the maintainer):** the limits hold everything that has a depth. 3D: world and
  overlay draws and every billboard (sized in pixels too, by its position's depth) are faded and cut at the comfort
  depth; background draws sit at the parallax of infinity, which the limit behind the screen keeps. 2D: a layer's or
  a draw's parallax is clamped to the limits in each frame (a layer asked for 20 px in front under a limit of 8
  stands 8 px in front). The readout counts the 3D draws only: the 2D numbers are the game's own and already known.
  Why: "say it once and the engine keeps it" (the user story); clamping a 2D shift costs one comparison.
- [x] **Q13 The class of the script and `nnh` options.** Stable from their first release, as the stability page
  has it today, or experimental with a new class on that page? Shared with spec 035's Q12 and specs 038 and 042.
  **Decided (2026-12-07, delegated by the maintainer):** stable from the release that ships them (`screenshot NAME
  anaglyph`, `nnh run --eye left|right|anaglyph`), as the stability page has it, the same answer as spec 035's Q12.
  Why: no new class for two small additive options; both are easy to keep.

The limit behind the screen (FR-9's "optionally behind it", AC-4) is kept by the separation, not by a cut: with
`max_behind` set, the frame's separation is capped so that infinity's parallax is at most that many pixels at the
current slider (it changes only with the slider and the camera's settings, never with what is drawn). This is in
D67 with Q1's answer.

## For the maintainer

Decisions taken for you that you may want to look at again (all in experimental headers, so each is cheap to
change):

1. **The limit fades and cuts** (Q1): each eye's near plane moves out to the comfort depth while a limit acts, so
   something flying into the camera vanishes at the limit (after a short fade) instead of standing out further.
2. **The limit behind the screen lowers the separation** (Q1, AC-4): with `max_behind` set the whole picture's depth
   is scaled down at high slider values; it never changes from frame to frame with the scene.
3. **A new experimental header `<nnh/stereo.hpp>`** (Q9) for 2D at a depth, and a **scope** for a single draw's
   depth instead of a new member in `DrawOptions`/`TextOptions`/`ShapeOptions`: `<nnh/gfx.hpp>` stays untouched.
4. **The right eye takes the odd pixel** (Q3).
5. **2D at a depth is clamped by the limit** (Q12): a layer asked to stand further in front than the limit stands at
   the limit.
6. **Stereo for 2D-only games is part B** (Q4): in part A, offsets act only in frames that draw 3D.
7. **Anaglyph pictures only on request** (Q7): `screenshot NAME anaglyph`; `eyes` writes what it writes today.
8. **AC-3's wording.** Decided by the maintainer (2026-12-09): each eye within 1.25 px of its `to_screen`, the
   separation within ½ px (review nit N3), as the tests already check.
9. **AC-9 on the console (2026-12-08, `comfort_bench.nnhs`)**: 2D at a depth adds no submission (16 both ways) and no
   frame time (16.71 ms a frame both ways), but about 0.46 ms of submit time for 256 items (4.835 → 5.293 ms); the
   readout over 64 draws costs 0.1191 ms, over the 0.05 ms target. **Your call**: a budget from these numbers, or a
   cheaper readout first. The six yes/no answers of T8.2 are yours to record.
