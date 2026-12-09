# Spec 042: 3D motion and collision

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open
questions); the eleven open questions decided 2026-12-08 under that delegation; [plan](plan.md) and
[tasks](tasks.md) written 2026-12-08 (D72, D73); **part A implemented, console and Linux checks passed, budgets set** (2026-12-08,
on the PC and Linux; [reviewed](../../docs/reviews/2026-12-07-spec-042.md) with the final Linux pass the same day;
console on the Old 3DS XL 2026-12-08: `check.nnhs` passed (`394CAD74`), `bench.nnhs` failed the targets and the maintainer set budgets from it on 2026-12-09; its re-run with them passed the same day)
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 026](../026-3d-foundation/spec.md) (`Vec3`, `Quat`, `Ray3`, `Sphere`, `Aabb3`, meshes),
[spec 015](../015-tweens-and-timers/spec.md) (tween sets, the frame clock), [spec 014](../014-data-assets/spec.md)
(data fields and references). Works with [spec 019](../019-collision-layers-and-queries/spec.md) (layer bits),
[spec 031](../031-hot-reload-assets/spec.md) (reloaded data) and
[spec 037](../037-deterministic-logic-kit/spec.md) (determinism rules, step clocks) without needing them.
Source: the game-gaps study, [S8](../../docs/plans/2026-12-07-game-gaps.md#s8-3d-motion-and-collision) (entries
G-33, G-34, G-37 and, as later work, G-35, G-36; the first game's feedback entries FB-009, FB-014, FB-018, FB-022 and,
later, FB-010, FB-028). Optional for games (constitution XI).

## Problem and goal

NNHGE's 3D draws. Almost everything that makes a 3D game *move* is left to the game: there is no curve to move
along, no test between a ray and a sphere, no tween of a 3D position or rotation, and a level file cannot hold a 3D
point or name a model. The first game on the engine, a rail shooter, wrote each piece as pure code with tests,
about 650 lines plus tests and an hour and a half, and one piece hid a real trap: its first rail (chords between
samples, linear interpolation) moved the ship up to **5 % too fast or too slow** where a short segment lay between
two long ones, and needed a rewrite with a proper arc-length table (FB-009). Its level data stores a position as "a
distance along the rail plus a `Vec2` plus loose floats" because data has no `Vec3` (FB-022), and a model as a
string the build cannot check, so a typo is found only when the game runs (FB-018). After this spec a game **moves
along a 3D curve by distance** with a tested accuracy, **tests spheres, rays and segments** against each other,
**tweens `Vec3` and `Quat`**, and **writes 3D points and model references in its data files**, all with the same
bits on the PC and the 3DS. A 3D camera rig and 3D parent-and-child transforms are the next pieces; this spec
names them and leaves them to later work (open question Q1).

## User stories

- As a game developer, I want to give a list of 3D points and move an object through them at a speed I choose, in
  metres per second and not in "curve parameter", so that a rail, a patrol route or a camera path moves evenly.
- As a game developer, I want the direction, up and right at any point of the path, so that a ship, a camera or a
  piece of scenery can be placed and turned along it.
- As a game developer, I want the speed to change by stretches of the path with an acceleration, so that a scripted
  flight slows for a set piece without my own state machine.
- As a game developer, I want to know whether a shot hit a sphere this frame even when it moved farther than the
  sphere is wide, so that fast shots never pass through targets.
- As a game developer, I want to pick the object under the touch point from the ray the engine already gives me,
  so that touching a 3D thing takes a few lines.
- As a game developer, I want to tween a 3D position or a rotation like I tween a `Vec2`, so that doors, pickups
  and camera moves reuse the tweens I know.
- As a game developer, I want to write `at = [40, 10, -400]` and `model = "models/drone"` in a data file and have
  the build tell me when the model does not exist, so that level mistakes are build errors.

## Functional requirements

### Curves and movement by distance

- **FR-1 A 3D curve through points.** A curve is made from the game's control points (four or more) and passes
  through every one of them without loops or cusps at uneven spacing. It is one block made at creation (or built
  over storage the game provides); nothing is allocated afterwards. Open and closed (looping) curves. (One kind of
  curve, as written, or several behind one interface: open question Q2.)
- **FR-2 By distance.** The curve has a total length and answers the position at a **distance** along it. Moving
  by equal distances covers equal lengths of curve within a documented error bound, which holds for uneven control
  points (a short segment between long ones). The position and the unit tangent at a raw parameter are available
  too.
- **FR-3 A frame along the path.** At a distance the curve gives an orthonormal forward, up and right from a
  reference up direction, continuous along the path, with a documented result where the path points straight
  along the reference. (A fixed reference, as written, or a frame carried along the path: open question Q4.)
- **FR-4 The nearest point.** For a world point the curve answers the distance along itself of its nearest point
  (within a documented tolerance), so a game can ask "where along the rail is this?".
- **FR-5 Bad input is refused.** Too few points, two equal consecutive points, a non-finite value or a point count
  over the capacity makes creation fail with an error that names the offending point; nothing is half-built.
- **FR-6 A follower.** A small value moves along a curve: a distance, a speed and an optional **speed profile** (a
  list of stretches, each with a start distance, a target speed and an acceleration). `advance()` moves it one
  frame of the frame clock. End behaviour: stop, loop or turn back. Queries: the distance, the current stretch,
  whether the end was reached this frame. The follower can also be moved by a step clock or by hand. It is not
  spec 025's `PathFollower`, which tells a 2D mover which waypoint of a found path to head for and leaves the
  movement to the game: this one owns a distance along a curve. The two get names that cannot be mistaken for
  each other (the plan's), and each page points to the other.
- **FR-7 The same bits.** For the same points and calls, every result of FR-1 to FR-6 is bit-identical on every
  host compiler and on the 3DS, at every optimisation level, and no intermediate value is subnormal for inputs in
  a documented range.

### Tests between 3D shapes

- **FR-8 Overlaps.** Sphere against sphere, point in sphere, sphere against box (`Aabb3`), box against box:
  yes or no, with a documented answer for shapes that exactly touch and the same answer on every system (squared
  distances are compared; no square root is taken).
- **FR-9 Rays and segments.** A ray against a sphere, a box and a plane: the nearest hit at or after the origin and
  within a maximum distance, with the distance, the point and the surface normal. A segment (a point that moved
  this frame) against a sphere and a box: the first hit and its fraction of the move. A moving sphere against a
  sphere (a shot with a radius). (Boxes and planes now, or only what the first game used: open question Q6.)
- **FR-10 Edges are defined.** A tangent ray hits. An origin inside a shape hits at distance 0. A zero-length
  segment is a point test. A parallel or backward ray misses. These are documented and tested, and the results are
  the same bits on the PC and the 3DS.
- **FR-11 Over the game's arrays.** One call tests a ray, a segment or a sphere against a strided view of the
  game's own spheres (as spec 019 does for boxes), with a layer mask, and returns the first hit or fills a
  caller's array with all hits. The mask is spec 019's: the same `Layers` bits and the same `detects` rule, not a
  second kind of mask, so one enum of the game serves 2D and 3D. No allocation. (Scope: open question Q6.)

### Tweens

- **FR-12 `Vec3` and `Quat` tweens.** A tween set animates a `Vec3` (by component) and a `Quat` (the short way, the
  result normalised), by pointer or by setter, with every feature tweens have today (easings, delay, loops, yoyo,
  sequences, callbacks, scene binding) and the same bits everywhere. A game that tweens neither type does not get
  the 3D math header pulled into its tween code.

### 3D values in data assets

- **FR-13 `Vec3` fields.** A data struct may have `nnh::Vec3` members, written `at = [40, 10, -400]`, with `.min`
  and `.max` checked per component like other numbers. A rotation field is open question Q7.
- **FR-14 A mesh reference.** A data struct may reference a model (`model = "models/drone"`). The build fails,
  with file, line and a "did you mean" suggestion, when no such model is in the assets, as it does for textures
  and sounds. `data::path(ref)` gives the path to load. A reloaded model or data file is announced as today.
- **FR-15 Sizes a developer can compute.** The data page states the size in bytes of each field kind (strings,
  lists, references), and the build's "struct too large" message gives the struct's size and its largest members.

### All of it

- **FR-16 Independent and free when unused.** Curves, shape tests, the tween kinds and the data kinds are separate:
  each can be used alone, none needs 3D drawing to be on, and a game that uses none links none. No allocation after
  creation; no exceptions, no RTTI.

## Acceptance criteria

- **AC-1** (FR-1, FR-2) Unit tests: the curve passes through each control point; on a path with a short segment
  between two long ones, 1,000 equal distance steps cover chord lengths that differ by less than the documented
  bound (target: 0.1 %, where the first game's first attempt reached 5 %); the total length matches a dense
  numerical integration within the bound; a closed curve returns to its start. On that uneven path the unit
  tangent never reverses between two of 10,000 neighbouring samples and the curve does not cross itself (no cusp,
  no loop); the position and the unit tangent asked by raw parameter agree with those asked by the matching
  distance; a curve built over
  storage the game gave allocates nothing at all and answers the same bits as one that made its own block.
- **AC-2** (FR-3, FR-4) Tests: forward, up and right are unit and perpendicular at 1,000 distances and never flip
  between neighbours; the nearest-point distance of points sampled from the curve round-trips within tolerance;
  on a path with a stretch that points straight along the reference up, the three directions are the documented
  ones there, still unit and perpendicular, and never NaN.
- **AC-3** (FR-5) Tests: three points, a repeated point and a NaN each fail with an error naming the point index.
- **AC-4** (FR-6) Tests: a follower with a three-stretch profile is at golden distances on fixed frames; it stops,
  loops or turns back as set; "reached the end" is true on exactly one frame. A follower moved by hand, one step
  per call on the frames a 3/10 rate would step (30 of 100), is where `advance()` puts it after 30 frames.
- **AC-5** (FR-8 – FR-10) Tests for every pair of FR-8 and FR-9, including the first game's seven cases (tangent,
  inside, parallel, behind, maximum distance, a segment that would tunnel, a zero-length segment) and a golden
  table of hit distances compared bit for bit.
- **AC-6** (FR-11) A test queries a view of 64 spheres with a layer mask: the first hit is the nearest unmasked
  one; "all hits" fills in order of distance and reports when the caller's array was too small.
- **AC-7** (FR-12) Tests: a `Vec3` tween and a `Quat` tween reach golden values on fixed frames, loop and yoyo; a
  rotation of more than half a turn goes the short way; a compile check shows `<nnh/tween.hpp>` alone does not
  include the 3D math header.
- **AC-8** (FR-13 – FR-15) `nnh-assetc` tests with fixtures in `tests/data/data_assets/`: a file with a `Vec3`
  list and a mesh reference converts and loads with the expected bits; a wrong model name fails with
  `file:line: ... no model 'models/dronee' ... did you mean 'models/drone'?`; an out-of-range component fails; an
  oversized struct's message carries its size. The fuzz target for data files still runs clean.
- **AC-9** A new `examples/rail`: an object follows a curve loaded from a data asset with a speed profile, markers
  are placed along the path from `Vec3` data and named models, shots are tested against spheres by segment, and a
  touch picks a sphere by ray. A self-check mode prints one checksum over 50,000 operations (curve queries,
  follower steps, shape tests, tweens), the same on the PC, the Linux VM and the 3DS (FR-7); that mode runs with
  3D drawing off and the tests' allocation counter reads 0 after creation (FR-16).
- **AC-10** `examples/rail/tests/check.nnhs` passes in the simulator and on the console (`nnh: PASS`): the
  self-check sum, a scripted flight's position lines, a touch pick; a screenshot per `RAIL_SHOT`.
- **AC-11** (console) On the Old 3DS XL, as targets replaced by budgets from the run: 64 position-and-frame queries
  under 0.2 ms; 1,000 sphere tests under 0.2 ms; 64 `Vec3` or `Quat` tweens cost what 64 `Vec2` tweens cost within
  25 %; 60 Hz holds in the example. The numbers written in the docs name the example's bench case and its date
  (spec 038 FR-16's rule, kept here whether or not that spec is built first).
- **AC-12** New API pages for the curve and the shape tests; `tween.md`, `data.md` and `math3d.md` updated; the
  models guide gains "moving things in 3D". (FR-15) `data.md` lists the size in bytes of every field kind, and for a
  fixture struct the size worked out from that table is the size the build's message reports.

## Non-goals

- **A 3D camera rig** (follow with lag, look-ahead, shake) and **3D parent-and-child transforms**. The study lists
  both (FB-010, FB-028); each is its own piece of work with its own console run and is not specified here (open
  question Q1). The first game composes parts as parent matrix × local matrix by hand in the meantime.
- Physics: rigid bodies, gravity, collision response, friction.
- Tests against triangles or meshes, capsules, oriented boxes, a broad phase or a spatial structure.
- Importing curves from modelling tools or glTF; a curve editor. Control points come from code or data assets.
- Pathfinding in 3D, skeletal animation.
- Drawing a curve beyond a debug helper the example may carry.

## Constraints

- **I**: the same API and the same bits on the PC and the 3DS; no platform `#ifdef` in public headers; nothing
  here needs platform work.
- **II**: evidence from the first game, whose whole-stage replay (23,679 frames along a rail) gives the same
  checksum on the PC and on an Old 3DS XL: curve and collision code can meet the "same bits" rule on this hardware
  at 60 Hz. Its curve and follower are 361 lines, its shape tests 65 with seven cases, its checked course table 160
  more. Data structs are limited to 16 KiB; the game had to cut a list from 256 to 192 entries without being able
  to compute sizes from the docs. A curve's tables are sized at creation and counted in the memory stats.
- **III**: public headers stay light: the curve and the shape tests in their own headers; `<nnh/tween.hpp>` and
  `<nnh/data.hpp>` gain no heavy include.
- **V**: no exceptions, no RTTI, no heap allocation per query or per frame, no `virtual` per object.
- **VI**: all of it is pure logic that runs without hardware: tests first, with golden values; the example and
  the console run prove the bits and the cost.
- **VIII**: header comments, API pages and the example ship with the code.
- **X**: the data converter's new field kinds are bounded and covered by the existing fuzz target.
- **XI**: every part is optional and independent (collision without curves, curves without data assets).
- **XII (stability)**: the curve and the shape tests arrive in **new headers, born experimental**. The tween kinds
  touch `<nnh/tween.hpp>` and the data kinds `<nnh/data.hpp>`, both stable: additive and **born experimental**
  (those headers become "stable with experimental parts"). That class covers the C++ side only. New data field
  kinds extend the **source input format**, which the stability page keeps for every file a 1.x build accepted
  and for which it has no experimental class: as the page stands, the written form of a `Vec3` field and of a mesh
  reference is final for 1.x from the release that ships it (open question Q11), so it is decided with care
  (open questions Q7, Q8).

## Open questions

All eleven are decided (2026-12-08, under the maintainer's delegation of 2026-12-07); the details are in the
[plan](plan.md) and in decisions D72 and D73.

- [x] **Q1 The camera rig and the 3D hierarchy.** Later parts of this spec, or their own specs after this one
  (numbered when they are written)? Recommendation: their own specs; this one stays pure math and data, with one
  console run.
  **Decided (2026-12-08, delegated by the maintainer):** their own specs, numbered when they are written; this spec
  names them as later work only. Why: the spec's own recommendation; each needs its own design and console run.
- [x] **Q2 Kinds of curve.** One kind that passes through its points (what the first game used), or also Bézier
  segments and straight polylines behind the same interface?
  **Decided (2026-12-08, delegated by the maintainer):** one kind, the centripetal Catmull-Rom spline (knots spaced
  by the square root of each chord), which passes through every point with no cusp and no self-intersection inside
  a segment at any spacing (Yuksel, Schaefer and Keyser, 2011). The description struct can gain a `kind` member at
  its end later. Why: the smallest choice that meets FR-1, and the curve the first game proved on the console.
- [x] **Q3 2D curves.** The same curve and follower for `Vec2` (enemy routes in a 2D shooter) in this spec? A 2D
  follower would sit beside spec 025's `PathFollower` (waypoints from a path search, steering): the pages must
  say which to use when, and the names must differ (FR-6).
  **Decided (2026-12-08, delegated by the maintainer):** no 2D variant. A 2D route uses the 3D curve with z = 0 (the
  same bits; `<nnh/math3d.hpp>` is light). The follower is `CurveCursor` (it owns a distance along a curve), a name
  that cannot be mistaken for spec 025's `PathFollower`; each page points to the other. Why: no FR asks for `Vec2`,
  and a second set of types would double the tests for no measured need.
- [x] **Q4 The up direction.** A fixed reference up (simple; undefined when the path points along it), or a frame
  carried along the path (no flips, but roll depends on the path's history), and is a roll per control point
  (banking) wanted?
  **Decided (2026-12-08, delegated by the maintainer):** a fixed reference up per curve (default +y); the frame is
  built by `look_rotation`'s rule, so where forward is parallel to the reference the up is ±z (+z along +up, −z along −up, as measured
  in the plan's T2.1 refinement), documented and never
  NaN. No carried frame and no roll per point (a game rolls the frame itself). Why: the smallest choice that meets
  FR-3; queries stay stateless (any distance, any order, the same bits), and it is what the first game's rail does.
- [x] **Q5 Accuracy and memory.** The error bound of FR-2 (0.1 % proposed) against the table size per segment;
  needs a measurement on the console before the plan fixes it.
  **Decided (2026-12-08, delegated by the maintainer):** the bound is 0.1 % (AC-1), met by an arc-length table of
  32 samples per segment (Simpson's rule per sample) and a fixed three Newton steps inside a sample, the first
  game's method: 4 bytes per sample, about 144 bytes per segment with its point and knot. The samples per segment
  are a description field (8 to 64, default 32), so a game can trade memory for accuracy. The accuracy is checked
  on the PC (the console computes the same bits); the **cost** was measured on the console
  (`examples/rail/tests/bench.nnhs`, 2026-12-08: 1.95 ms for 64 queries). If 64 position-and-frame queries miss 0.2 ms there, the design's fallback is
  already built: the cursor keeps its sample index (no binary search per frame), and a smaller table. Why: the
  method the first game measured, whose whole-stage replay matched on the Old 3DS XL; only the cost needs the
  console.
- [x] **Q6 The shape set and the views.** Are boxes and planes needed now or only spheres, rays and segments
  (what the first game used)? Is FR-11 (queries over the game's arrays with layers) in scope, or do games loop?
  **Decided (2026-12-08, delegated by the maintainer):** FR-8 to FR-11 as written: rays against spheres, boxes and
  planes; segments against spheres and boxes; a moving sphere against a sphere; views over the game's **spheres**
  with spec 019's `Layers` mask. Box views wait for a game that needs them. Why: each test is a few lines with
  closed-form edges, and the views keep per-frame loops out of games.
- [x] **Q7 Rotations in data.** A `Quat` field written as four numbers, as three angles, or no rotation kind (games
  write angles as floats, as the first game does)? If angles: the engine's API uses radians everywhere, and a
  hand-written file may read better in degrees or turns; the unit of a file is part of this question, and once
  shipped it is final for 1.x (Q11).
  **Decided (2026-12-08, delegated by the maintainer):** no rotation kind in this spec; games write angles as
  floats, as the first game does. Why: the smallest choice; a written form is final for 1.x once shipped (Q11), so
  its unit waits for a game that asks for it.
- [x] **Q8 References.** Only a mesh reference, or also references to sprite libraries, tilemaps and fonts while
  the converter is open?
  **Decided (2026-12-08, delegated by the maintainer):** only the mesh reference (`MeshRef`, written `model =
  "models/drone"`, checked against the `.gltf` and `.glb` files of the assets). Why: the smallest choice that meets
  FR-14; each further kind is one more written form frozen for 1.x.
- [x] **Q9 Where the shape tests live.** A new header, or `<nnh/math3d.hpp>` (stable; `Ray3` is there, while
  `Sphere` and `Aabb3` are in the experimental mesh header and would have to move)?
  **Decided (2026-12-08, delegated by the maintainer):** a new experimental header `<nnh/collision3d.hpp>`, in
  spec 019's namespace `nnh::collision` (overloads by type). `Sphere` and `Aabb3` move there from the experimental
  `<nnh/mesh.hpp>`, which includes the new header, so game code compiles unchanged; `Plane` is new. The stable
  `<nnh/math3d.hpp>` is untouched. Why: the stable header stays as it is, the shapes become usable without the
  drawing header, and 2D and 3D queries share one namespace and one mask.
- [x] **Q10 When.** The study ranks this last: every piece has a tested workaround in the first game. After the
  other seven, or earlier because any second 3D game starts here?
  **Decided (2026-12-07, delegated by the maintainer):** last of the eight (037, 035, 036, 040, 041, 039, 038, 042).
  Why: the study's ranking; the first game has a tested workaround for every piece.
- [x] **Q11 The class of the new data kinds.** Stable from their first release, as the stability page has it today
  for source input formats, or experimental with a new class on that page? Shared with spec 035's Q12 and specs
  038 and 041.
  **Decided (2026-12-08, delegated by the maintainer):** the written forms (`at = [x, y, z]` and a model path) are
  stable from the release that ships them, as the stability page has it: the same answer as spec 035's Q12 and
  spec 041's Q13. The C++ side (`MeshRef`, `Vec3` members, the tween kinds) is experimental. Why: no new class on
  the page, and both written forms are the obvious ones, easy to keep.

## For the maintainer

Decisions taken for you that you may want to look at again (the C++ side is experimental and cheap to change; the
two written data forms are not):

1. **The written forms in data files are final once released** (Q11): `at = [40, 10, -400]` and `model =
   "models/drone"`.
2. **No rotation kind in data files** (Q7) and **only a mesh reference** (Q8).
3. **A fixed up direction** (Q4): the frame along a curve follows `look_rotation`'s rule; where the path runs along
   the reference up, the frame's up turns to ±z (+z along +up, −z along −up). No banking per point.
4. **3D edges differ from 2D on purpose** (FR-10): a tangent ray hits and a start inside hits at distance 0, while
   spec 019's 2D queries count touching as not hitting.
5. **`Sphere` and `Aabb3` move** from `<nnh/mesh.hpp>` to the new `<nnh/collision3d.hpp>` (Q9); the mesh header
   includes it, so code compiles unchanged.
6. **One curve kind and no 2D variant** (Q2, Q3); the follower is `CurveCursor`, with speeds in units per second.
7. **An oversized data struct** (FR-15) is refused by the schema check the build already runs (the schema program),
   not by a `static_assert`, so the message can give the struct's size, the limit and its three largest members
   (D73). The game's own sources then compile and the build fails one step later, at the schema.
8. **AC-11's budgets.** Decided by the maintainer (2026-12-09): the console run (2026-12-08) measured 64
   position-and-frame queries at 1.95 ms (about 30 µs each; a rail game asks a few a frame), 1,000 ray-sphere tests at
   1.91 ms, 64 tweens at 0.200 ms (`Vec2`), 0.213 ms (`Vec3`) and 0.273 ms (`Quat`, 1.37 ×); the budgets are 2.5 ms,
   2.4 ms and 1.7 × (`examples/rail/bench.cpp`). Fewer samples (S = 16) were considered and rejected: the cost is the
   three Newton steps and the frame, not the table search.
