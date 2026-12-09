# Plan 042: 3D motion and collision

Status: approved 2026-12-08 (written under the maintainer's delegation of 2026-12-07; decisions D72, D73 proposed);
**implemented, console and Linux checks passed, budgets set** ([review](../../docs/reviews/2026-12-07-spec-042.md) and final Linux pass 2026-12-08; console on the Old 3DS XL 2026-12-08: `check.nnhs` passed (`394CAD74`), `bench.nnhs` failed the targets and the maintainer set budgets from it on 2026-12-09; its re-run with them passed the same day)
Spec: [spec.md](spec.md) · Tasks: [tasks.md](tasks.md)

Everything here is pure logic on plain values: a curve and a cursor that moves along it by distance, closed-form
tests between 3D shapes, two more tween kinds and two more data field kinds. No platform work, no drawing, no
events. The first game's rail (`operacao-retorno/src/rail/`, read as a reference, 361 lines with tests) is the
proven starting point for the curve and the cursor; its shape tests (65 lines, seven cases) for collision.

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | Pure core code; no platform code at all. FR-7 asks for the same bits: every source compiled with `-ffp-contract=off`, only + − × ÷ and correctly rounded square roots, in a fixed order (spec 026's rule, D44). |
| II 3DS constraint | ✅ | A curve's table is 4 bytes per sample (default 32 samples per segment); queries allocate nothing; costs are budgets from the console run of 2026-12-08 (AC-11). |
| III Build speed | ✅ | Two new light headers (`curve.hpp`, `collision3d.hpp`: `math3d.hpp`, `collision.hpp`, `result.hpp`); `tween.hpp` and `data.hpp` gain forward declarations only (AC-7). |
| IV Event-driven | ✅ | No events: queries return values (the "query for state" rule); `CurveCursor::reached_end()` is a one-frame query a game may turn into its own event. |
| V No hidden costs | ✅ | One block per curve at creation (or the game's storage); nothing per query, per frame or per tween. |
| VI Spec + test first | ✅ | Every FR has unit tests with golden values, run with and without flush-to-zero (spec 037's `floats::FlushScope`). |
| VII Small files | ✅ | One concept per file under `src/curve/` and `src/collision3d/` (file table below); all < 200 lines planned. |
| VIII Documented API | ✅ | `docs/api/curve.md` and `collision3d.md`, updates to `tween.md`, `data.md`, `math3d.md`, `mesh.md`, the models guide; `examples/rail`. |
| IX Clean and legal | ✅ | Catmull-Rom (Barry and Goldman 1988; centripetal: Yuksel et al. 2011) and the slab and quadratic tests are textbook; written fresh from the papers and the game's own zlib code (same author). REFERENCES entries. |
| X Safe by default | ✅ | Creation validates every point (FR-5); views are bounds-checked; the converter's new kinds are bounded and fuzzed (`fuzz_data`, `fuzz_data_index`); a new `fuzz_curve_ops`. |
| XI Opt-in, never in the way | ✅ | Each part alone (FR-16): no 3D drawing needed, a game that uses none links none; the `Quat` tween's math is reached only through the `Quat` template path (D73). |
| XII Keep the promise | ✅ | New headers born experimental; additive experimental parts in the stable `tween.hpp` and `data.hpp`; `Sphere`/`Aabb3` move between experimental headers (`mesh.hpp` includes the new one); the two written data forms are stable from their release (Q11). |

## Design

### Public API

```cpp
// <nnh/curve.hpp> — experimental (D72)
namespace nnh {
inline constexpr int kMinCurvePoints = 4;
inline constexpr int kMaxCurvePoints = 1024;

struct CurveDesc {
    const Vec3* points = nullptr;   ///< copied at creation
    int count = 0;                  ///< 4..1024
    bool closed = false;            ///< a loop: the last point joins the first
    Vec3 up{0, 1, 0};               ///< the reference up of frame_at (FR-3)
    int samples_per_segment = 32;   ///< 8..64: the arc-length table (Q5)
};

/// A point on the curve and its basis: forward along it, up and right across it (look_rotation's basis:
/// cross(right, up) = −forward). Orthonormal.
struct CurveFrame { Vec3 position{}; Vec3 forward{0, 0, -1}; Vec3 up{0, 1, 0}; Vec3 right{1, 0, 0}; };

class Curve3 {
public:
    static Result<Curve3> create(const CurveDesc& desc);                  ///< one block, tag "curve"
    static std::size_t bytes_for(const CurveDesc& desc);                  ///< 0 for an invalid count
    static Result<Curve3> create_in(const CurveDesc& desc, void* storage, std::size_t bytes); ///< allocates nothing
    Curve3() = default; ~Curve3(); Curve3(Curve3&&) noexcept; Curve3& operator=(Curve3&&) noexcept; // move-only

    bool valid() const;
    bool closed() const;
    int point_count() const;
    int segment_count() const;              ///< count − 1 open, count closed
    float length() const;
    float point_distance(int i) const;      ///< the distance of control point i (closed: point_count() → length())

    // By distance (open: clamped to 0..length; closed: wrapped). Non-finite → 0.
    Vec3 position_at(float distance) const;
    Vec3 tangent_at(float distance) const;  ///< unit
    CurveFrame frame_at(float distance) const;

    // By raw parameter t in 0..segment_count() (segment = floor, u = fraction) (FR-2).
    Vec3 position_at_param(float t) const;
    Vec3 tangent_at_param(float t) const;   ///< unit
    float distance_at_param(float t) const;
    float param_at(float distance) const;

    /// The distance of the curve's point nearest `p` (FR-4). Whole curve: one pass over the samples, then a
    /// refinement inside the best sample; cost O(samples) — load time or rare queries.
    float nearest(Vec3 p) const;
    /// The same, searching only `window` units of distance either side of `near` (per-frame use).
    float nearest(Vec3 p, float near, float window) const;
};

// The cursor (FR-6). Not spec 025's PathFollower (waypoints of a found 2D path, steering left to the game):
// this one owns a distance along a curve.
struct SpeedStretch {
    float from = 0;       ///< distance where the stretch starts (ascending; the first at 0)
    float speed = 0;      ///< target speed, units per second
    float accel = 0;      ///< units per second², ≥ 0; 0 = jump to the target
};
struct SpeedProfile { const SpeedStretch* stretches = nullptr; int count = 0; }; ///< borrowed
enum class CurveEnd : std::uint8_t { Stop, Loop, Bounce };

class CurveCursor {   // a value, ≤ 32 bytes, trivially copyable
public:
    CurveCursor() = default;
    explicit CurveCursor(float speed, CurveEnd end = CurveEnd::Stop);
    void set_profile(SpeedProfile profile);  ///< validated (ascending, finite): misuse asserts / logs and is ignored
    void set_distance(float distance);       ///< by hand (a checkpoint); keeps the speed
    void set_speed(float speed);
    void advance(const Curve3& curve);       ///< one 60 Hz frame: speed towards the stretch's, then the distance
    float distance() const; float speed() const; int stretch() const; ///< −1 without a profile
    bool forward() const;                    ///< false while a Bounce runs back
    bool reached_end() const;                ///< true on exactly the frame an end was reached (Stop, Loop, Bounce)
    Vec3 position(const Curve3& curve) const; CurveFrame frame(const Curve3& curve) const;
};
}

// <nnh/collision3d.hpp> — experimental (D72). Includes <nnh/math3d.hpp> and <nnh/collision.hpp> (Layers).
namespace nnh {
struct Aabb3 { Vec3 min{}; Vec3 max{}; };          // moved from <nnh/mesh.hpp>
struct Sphere { Vec3 center{}; float radius = 0; }; // moved from <nnh/mesh.hpp>
struct Plane { Vec3 normal{0, 1, 0}; float offset = 0; }; ///< points p with dot(normal, p) = offset; unit normal

namespace collision {
struct Hit3 {
    float distance = 0;  ///< rays: along the ray, in units of its direction's length; casts: fraction × |move|
    float fraction = 0;  ///< casts: of the move, 0..1; rays: distance / max_distance
    Vec3 point{};        ///< entry point (sphere_cast: the moving sphere's centre at contact)
    Vec3 normal{};       ///< unit, out of the shape (planes: facing the ray); (0, 0, 0) when inside
    int index = -1;      ///< views: the sphere's index
    bool inside = false; ///< the start was inside the shape (distance 0)
};

// FR-8: squared distances; touching overlaps (closed shapes), on every system the same answer.
bool contains(const Sphere& s, Vec3 p);
bool contains(const Aabb3& b, Vec3 p);
bool overlaps(const Sphere& a, const Sphere& b);
bool overlaps(const Sphere& s, const Aabb3& b);
bool overlaps(const Aabb3& a, const Aabb3& b);

// FR-9, FR-10: the nearest hit with 0 ≤ distance ≤ max_distance. Tangent hits; a start inside hits at 0
// (inside = true); parallel and backward miss; a zero direction or a negative or NaN maximum misses.
bool raycast(const Ray3& ray, float max_distance, const Sphere& s, Hit3& hit);
bool raycast(const Ray3& ray, float max_distance, const Aabb3& b, Hit3& hit);
bool raycast(const Ray3& ray, float max_distance, const Plane& p, Hit3& hit);
// A point that moved this frame: from → to; a zero-length move is a point test (fraction 0).
bool segment_cast(Vec3 from, Vec3 to, const Sphere& s, Hit3& hit);
bool segment_cast(Vec3 from, Vec3 to, const Aabb3& b, Hit3& hit);
bool sphere_cast(const Sphere& moving, Vec3 to, const Sphere& target, Hit3& hit); ///< a shot with a radius

// FR-11: views over the game's spheres (spec 019's box views, for spheres), spec 019's Layers and detects.
struct SphereView { const void* first = nullptr; int count = 0; int stride = sizeof(Sphere);
                    const void* layers = nullptr; int layers_stride = sizeof(Layers); };
SphereView sphere_view(const Sphere* spheres, int count);
SphereView sphere_view(const Sphere* spheres, const Layers* layers, int count);
template <typename T, typename L = Layers>
SphereView sphere_view(const T* items, int count, Sphere T::*sphere, L T::*layers = nullptr);
struct SphereFilter { Layers mask = kAllLayers; int ignore = -1; };

bool raycast(const Ray3& ray, float max_distance, const SphereView& v, Hit3& hit, const SphereFilter& f = {});
int raycast_all(const Ray3& ray, float max_distance, const SphereView& v, Hit3* hits, int capacity,
                const SphereFilter& f = {});   ///< sorted by distance (ties: lowest index); returns the total
bool segment_cast(Vec3 from, Vec3 to, const SphereView& v, Hit3& hit, const SphereFilter& f = {});
int segment_cast_all(Vec3 from, Vec3 to, const SphereView& v, Hit3* hits, int capacity, const SphereFilter& f = {});
bool sphere_cast(const Sphere& moving, Vec3 to, const SphereView& v, Hit3& hit, const SphereFilter& f = {});
int spheres_overlapping(const SphereView& v, const Sphere& s, int* indices, int capacity, const SphereFilter& f = {});
} // namespace collision
}

// <nnh/tween.hpp> (stable; experimental additions, D73): TweenValue also accepts nnh::Vec3 and nnh::Quat
// (forward-declared; include <nnh/math3d.hpp> to use them). Quat: the short way, normalised; `by` = delta × start.
tweens_.to(&door_.position, nnh::Vec3{0, 3, 0}, nnh::Duration::from_ms(600), {.ease = nnh::Ease::CubicOut});
tweens_.to(&turret_.rotation, nnh::quat_axis_angle({0, 1, 0}, 2.5f), nnh::Duration::from_ms(400));

// <nnh/data.hpp> (stable; experimental additions, D73)
namespace nnh::data {
struct MeshRef { std::uint32_t id = 0; bool empty() const; friend bool operator==(MeshRef, MeshRef) = default; };
const char* path(MeshRef ref);  ///< what load_mesh() takes
}
// nnh::Vec3 members (forward-declared; the schema source includes <nnh/math3d.hpp>):
//   NNH_DATA_FIELD(at, .min = -1000, .max = 1000)   → `at = [40, 10, -400]`, each component in range
//   NNH_DATA_FIELD(model)                           → `model = "models/drone"`, checked by the build
```

Edge rules written into the headers and pages (FR-10, AC-5):

| Case | Sphere | Box | Plane |
|------|--------|-----|-------|
| Tangent / grazing | hits (discriminant exactly 0 counts) | hits (closed slabs: an edge or a face plane counts) | — |
| Origin inside / on | distance 0, `inside`, normal 0 | distance 0, `inside`, normal 0 | on the plane: distance 0, normal facing against the direction |
| Parallel | — | outside the slab: miss; inside it: the other slabs decide | miss (even on the plane) |
| Behind / away | miss | miss | miss |
| Beyond `max_distance` | miss (equal counts) | miss | miss |
| Zero-length segment | `contains` → hit at fraction 0 | the same | — |

### Algorithms (D72)

- **Curve.** Centripetal Catmull-Rom, knots `t(i+1) − t(i) = √|P(i+1) − P(i)|`, open curves with mirrored phantom
  ends `2·P0 − P1` (the curve starts at P0 and ends at P(n−1)), closed curves wrapping indices. A segment is
  evaluated by Barry and Goldman's pyramid in **segment-local terms** (points minus P1, knots minus t1): the first
  game measured up to 5 % step error from rounding with world coordinates in the thousands otherwise. The tangent
  is the pyramid differentiated (the game's `tangent`). The arc table: per sample, Simpson's rule on |dP/du|,
  summed in order. A distance: binary search in the table, a linear guess, then exactly three Newton steps on
  `arc(u_lo, u) = wanted`, clamped to the sample. All in a fixed order, so the bits are fixed.
- **Frame.** `forward = normalize(tangent)`; `right = normalize(cross(forward, up))`; `up' = cross(right,
  forward)`; when `|cross|²` is below 2⁻¹⁰⁰ (parallel), `look_rotation`'s rule (up ∓z), taken from the same helper
  so the two never disagree.
- **Nearest.** Squared distance at every sample's position (evaluated, not stored: no 12-byte-per-sample table),
  the best sample, then a fixed 8 steps of a bracketing search (golden-section) in its two neighbours. Tolerance
  documented and tested: 1e-3 units or 1e-5 of the length, whichever is larger (AC-2).
- **Cursor.** Per frame: target = the stretch at the distance (last `from` ≤ distance; with no profile the cursor's
  own speed); `speed` moves towards it by `accel / 60` (0 = at once); `distance += ±speed / 60`; then the end
  rule. Divisions by the constant 60.0f (exact rule, the same bits). It caches the table index of its last sample
  (`hint`), so a frame's lookup starts there and walks at most a few entries: the Q5 fallback, built from the
  start because it is cheap.
- **Shapes.** Ray–sphere: `m = o − c`, `b = dot(m, d)`, `c' = dot(m, m) − r²`; `c' ≤ 0` inside; `b > 0` and `c' >
  0` away; `disc = b² − dot(d, d)·c'`; `disc < 0` miss; `t = (−b − √disc) / dot(d, d)`. Ray–box: closed slabs, the
  entering axis by the larger entry (ties: x, then y, then z). Ray–plane: `denom = dot(n, d)`, 0 → miss. Segment:
  the ray with direction `to − from` and maximum 1. Moving sphere: the ray against the sphere of radius `r1 + r2`.
  One correctly rounded square root per hit; no other libm.

### Events introduced

None (query for state). A game that wants one publishes its own on `reached_end()` or on a hit.

### Files

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `engine/core/include/nnh/curve.hpp` | new | `Curve3`, `CurveDesc`, `CurveFrame`, `CurveCursor`, `SpeedProfile` (experimental) |
| `engine/core/include/nnh/collision3d.hpp` | new | `Sphere`, `Aabb3`, `Plane`, `Hit3`, the tests, `SphereView` (experimental) |
| `engine/core/include/nnh/mesh.hpp` | changed | `Sphere`/`Aabb3` removed; includes `collision3d.hpp` |
| `engine/core/src/curve/curve_block.hpp` | new | the block layout (header, points, knots, table) and its size |
| `engine/core/src/curve/curve_create.cpp` | new | validation (FR-5 messages), knots, table; `create`, `create_in`, `bytes_for`, move, destroy |
| `engine/core/src/curve/curve_segment.hpp/.cpp` | new | the pyramid: position and tangent of segment `s` at `u`, in local terms |
| `engine/core/src/curve/curve_locate.cpp` | new | distance ↔ (segment, u): the table search and Newton; param queries |
| `engine/core/src/curve/curve_queries.cpp` | new | `position_at`, `tangent_at`, `frame_at`, `point_distance` |
| `engine/core/src/curve/curve_nearest.cpp` | new | both `nearest` |
| `engine/core/src/curve/curve_cursor.cpp` | new | `CurveCursor` |
| `engine/core/src/collision3d/overlaps3d.cpp` | new | `contains`, `overlaps` |
| `engine/core/src/collision3d/raycast3d.cpp` | new | ray against sphere, box, plane |
| `engine/core/src/collision3d/casts3d.cpp` | new | `segment_cast`, `sphere_cast` |
| `engine/core/src/collision3d/sphere_view.cpp` | new | the view queries, the sorted "all" buffer |
| `engine/core/src/math3d/frame_basis.hpp/.cpp` | new | `look_rotation`'s basis rule as one helper shared with `frame_at` (internal) |
| `engine/core/include/nnh/detail/tween_detail.hpp` | changed | `Vec3`, `Quat` forward declarations, kinds, `tween_use_quat()` |
| `engine/core/include/nnh/tween.hpp` | changed | doc comment; the `Quat` path calls `detail::tween_use_quat()` |
| `engine/core/src/tween/tween_values.cpp` | changed | `Vec3` pack/write; `Quat` through the hook |
| `engine/core/src/tween/tween_quat.cpp` | new | the `Quat` hook: short way at the start, `by`, `nlerp` write |
| `engine/core/include/nnh/data.hpp` | changed | `Vec3` forward declaration, `MeshRef`, `path(MeshRef)` |
| `engine/core/include/nnh/detail/data_schema.hpp`, `data_kinds.hpp`, `data_tables.hpp`, `data_access.hpp` | changed | `FieldKind::Vec3`, `MeshRef`, Vec3 ranges, `DataRefKind::Mesh`; the size `static_assert` removed |
| `engine/core/src/data/schema_check.cpp` | changed | the 16 KiB limit with size, limit and three largest members (FR-15) |
| `engine/core/src/data/data_apply.cpp`, `index_format.hpp`, `index_validate.cpp`, `data_index.cpp`, `schema_write.cpp`, `schema_fingerprint.cpp` | changed | the new kinds; index version 2 with the mesh group in the reserved field (version 1 still read) |
| `tools/assetc/src/schema_read.cpp`, `data_values.cpp`, `data_refs.cpp`, `data_index_build.cpp` | changed | `vec3` and `mesh` kinds, `[x, y, z]`, mesh catalogue from `.gltf`/`.glb`, "did you mean" |
| `engine/core/CMakeLists.txt` | changed | the two source lists with `-ffp-contract=off;-fno-math-errno`; the tween source |
| `tests/curve/`, `tests/collision3d/`, `tests/tween/test_tween3d.cpp`, `tests/tween/tween_light_check.cpp`, `tests/data_assets/…`, `tests/data/data_assets/…` | new | below |
| `tests/fuzz/fuzz_curve_ops.cpp` (+ libFuzzer stub) | new | arbitrary points and queries: no crash, no non-finite result from a valid curve |
| `examples/rail/` | new | the example (AC-9, AC-10, AC-11) |
| `docs/api/curve.md`, `docs/api/collision3d.md` | new | API pages (experimental) |
| `docs/api/tween.md`, `data.md`, `math3d.md`, `mesh.md`, `pathfinding.md`, `stability.md`, `docs/guides/models.md`, `docs/REFERENCES.md` | changed | AC-12, the cross-links of FR-6, the stability rows |

### Data and memory

- `Curve3`: one block = 32-byte header + 12·n (points) + 4·(n + 3) (knots) + 4·(segments·S + 1) (table). With
  S = 32: about 144 bytes per segment; a 32-point open rail is 4.6 KB; the 1024-point maximum is 146 KB (S = 32)
  or 37 KB (S = 8). Tag `curve` (one of `mem::kMaxTags` 48; the headroom is checked in T1.1). `create_in`
  writes the same layout into the game's storage (alignment 4; `bytes_for` reports the size) and allocates
  nothing (AC-1).
- `CurveCursor`: ≤ 32 bytes (a `static_assert` per layout), no allocation.
- Shape tests and views: no state, no allocation; the "all" buffers are the caller's.
- Tweens: no new memory; `Quat` uses the slot's four floats (the slot's size `static_assert` unchanged).
- Data: `Vec3` 12 bytes, `MeshRef` 4; the index gains 10 bytes per referenced model plus its path.
- Determinism range (FR-7), written in both pages: coordinates of magnitude 0 or within 2⁻²⁰…2²⁰, consecutive
  points at least 10⁻³ apart, radii and distances within the same range. Inside it no intermediate is subnormal;
  proved by running every golden test also under `floats::FlushScope` and comparing bits.

Time budgets (AC-11; each names its bench case in `examples/rail`). The targets were 64 position-and-frame queries
< 0.2 ms (`bench curve`), 1,000 sphere tests < 0.2 ms (`bench shapes`), 64 `Vec3` or `Quat` tweens within 25 % of 64
`Vec2` tweens (`bench tweens`), the example at 60 Hz. The console run (2026-12-08) measured 1.95 ms, 1.91 ms and
1.37 ×; **decided by the maintainer (2026-12-09): budgets 2.5 ms, 2.4 ms and 1.7 ×**.

### Platform work

- pc: none.
- 3ds: none (the console runs `examples/rail` for the bits and the costs).
- fake (tests): none; tests use spec 037's `floats::FlushScope` and the test framework's allocation counter.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1 | `tests/curve/test_curve_create.cpp`: through every point (open, closed), `create_in` allocates 0 (counter) and answers the same bits as `create`; `test_curve_shape.cpp`: on the uneven path the unit tangent never reverses between 10,000 neighbouring samples, no self-crossing (AC-1) |
| FR-2 | `tests/curve/test_curve_distance.cpp`: 1,000 equal steps on a short-between-long path, chords within 0.1 %; total length vs a dense numerical integration (10⁵ chords in double, test-side) within 0.1 %; closed curve returns to its start; param ↔ distance agree; `samples_per_segment` 8 and 64 |
| FR-3 | `tests/curve/test_curve_frame.cpp`: unit and perpendicular at 1,000 distances, no flip between neighbours; a vertical stretch gives the documented ±z up (+z along +up), never NaN (AC-2) |
| FR-4 | `tests/curve/test_curve_nearest.cpp`: 500 points sampled from the curve round-trip within tolerance; points off the curve against a brute-force scan; the windowed form agrees inside its window |
| FR-5 | `tests/curve/test_curve_create.cpp`: 3 points, a repeated point, NaN, too many points: `InvalidArgument` naming the index ("point 3 repeats point 2"); nothing allocated after a failure (AC-3) |
| FR-6 | `tests/curve/test_curve_cursor.cpp`: three-stretch profile at golden distances on fixed frames; Stop, Loop, Bounce; `reached_end` on exactly one frame; by hand on a 3/10 `StepClock`'s 30 of 100 frames = 30 `advance()` calls (AC-4) |
| FR-7 | every curve, cursor and shape golden test runs twice, plain and under `FlushScope` (same bits); the example's self-check sum the same on the PC, Linux (GCC 13/14, 32-bit, Clang) and the console (pending) |
| FR-8 | `tests/collision3d/test_overlaps3d.cpp`: every pair, exact touching, `contains` boundaries |
| FR-9, FR-10 | `tests/collision3d/test_raycast3d.cpp`, `test_casts3d.cpp`: every pair; the first game's seven cases (tangent, inside, parallel, behind, maximum distance, a tunnelling segment, a zero-length segment); a golden table of hit distances compared bit for bit (AC-5) |
| FR-11 | `tests/collision3d/test_sphere_view.cpp`: 64 spheres with a mask; first hit = nearest unmasked; "all" sorted, ties by index, the total beyond `capacity`; member-pointer views; `ignore` (AC-6) |
| FR-12 | `tests/tween/test_tween3d.cpp`: `Vec3` and `Quat` goldens on fixed frames, loops, yoyo, sequences, setters, scene binding, a rotation of more than half a turn goes the short way, `by` on a `Quat`; `tests/tween/tween_light_check.cpp`: with only `<nnh/tween.hpp>`, `nnh::Vec3` is incomplete (a concept check, AC-7) |
| FR-13, FR-14 | `tests/data_assets/test_data_vec3.cpp` and `nnh-assetc` tests with fixtures `tests/data/data_assets/vec3_*`, `mesh_ref_*`: converts and loads with the expected bits; `no model 'models/dronee' ... did you mean 'models/drone'?`; an out-of-range component; the index's mesh group; `fuzz_data` and `fuzz_data_index` still clean (AC-8) |
| FR-15 | `tests/data_assets/test_schema_check.cpp`: an oversized fixture struct's message carries size, limit and three largest members; `docs/api/data.md`'s size table gives the same size for that fixture (AC-12) |
| FR-16 | the example's check mode with 3D drawing off (`max_draws_3d` 0) and `COUNT_NEW`: `new` calls 0 after creation; `nm` of a 2D example shows no curve, collision3d or `tween_quat` symbols |
| AC-9, AC-10 | `examples/rail` (`RAIL_DEMO=showcase|check|bench`, `RAIL_SHOT=…`), `tests/check.nnhs` PASS in the simulator and on the console (2026-12-08) |
| AC-11 | `examples/rail/tests/bench.nnhs` (judged in Development on the console; measured only in the simulator): failed the targets 2026-12-08; budgets set 2026-12-09; re-run PASS 2026-12-09 |

## Risks and alternatives

- **The 0.1 % bound on paths unlike the test's.** The bound is proved on the spec's path (short between long) and
  two more shapes; the page states it per sample density, and `samples_per_segment` is the game's lever.
- **Cost on the Old 3DS** (Q5): the cursor's hint avoids the binary search; if 64 frames still miss 0.2 ms, the
  next fallback is S = 16 (accuracy re-measured on the PC). The console run (1.95 ms) and the maintainer (2026-12-09) rejected S = 16: the Newton steps and the frame dominate; the budget is 2.5 ms.
- **`nearest` over long curves** is O(samples): documented as a load-time query; the windowed form is the
  per-frame one.
- **Moving `Sphere`/`Aabb3`** could break code that forward-declares them (not covered by the promise, and both
  headers are experimental); `gfx3d.hpp` and `mesh.hpp` get them through the include.
- **The size check leaving the compiler**: a game without `DATA_SCHEMA` has no data types (the macros live only in
  schema sources), so no oversized type escapes; core's loader keeps refusing a description over the limit.
- **Alternative rejected: a carried (rotation-minimising) frame** (Q4) — history-dependent, so a query would need
  state or a table; a later per-point roll can be added without changing this API.
- **Alternative rejected: storing sample positions** for `nearest` (3× the memory for a rare query).

## Constitution Check (after design)

Unchanged from the first check. Two points looked at again: (III) `collision3d.hpp` includes `collision.hpp` for
`Layers` — that header is `math.hpp` + `<cstdint>`, measured as light in spec 019; `mesh.hpp` now includes
`collision3d.hpp`, adding `collision.hpp` to 3D games' includes, which is cheaper than a third header holding
`Layers` alone. (XII) `<nnh/tween.hpp>` and `<nnh/data.hpp>` become "stable with experimental parts"; the
stability page and `docs_tool.py check` are updated in the docs task.

## Stage 0 results

- Baseline: the tree at `366ee11` (spec 038's reviewed and Linux-checked state plus this plan's docs). Its `ctest`
  runs were spec 038's final pass; no code changed since.
- `3ds-release` `hello.3dsx` SHA-256 `0194e9b4a89d6fdbff448d708332fb015200ed291dde918dd86ae114dc06b66a` — **unchanged**
  after stages 1–6 (a 2D game links none of this).
- `nm -C` of `pc-release`: `hello` 4,120 lines, `platformer` 6,535 lines (recorded; compared at the end of stage 7).
- Memory tags: 48 named in the engine's sources against `mem::kMaxTags` 48, but a slot is taken only at first use; a
  game reaches `curve` only when it makes a curve (the rail example uses well under half the table).

## Stage refinements (found while building, 2026-12-08)

- **T2.1, the basis helper:** it already existed: `detail::look_basis` in `src/math3d/math3d_internal.hpp`, shared by
  `look_rotation` and `look_at`. `frame_at` calls it (no new `frame_basis.*` files, `math3d` untouched). Where the
  reference up is along z and the path along z too, `look_basis`'s own fallback would be degenerate, so `frame_at`
  passes +y as the reference there. The documented rule, measured: travelling along +up the frame's up is **+z**,
  along −up **−z** (the plan's "∓z" read the other way round).
- **Knots stored as intervals:** the block keeps √chord per point pair (segments + 2 floats) instead of cumulative
  knots: the local terms need only the intervals, and no large cumulative value is subtracted. Block size: 32 + 12·n
  + 4·(segments + 2) + 4·(segments·S + 1).
- **The nearest point:** 8 golden-section steps cannot reach the tolerance (they shrink two sample intervals only to
  about 2 %); it takes **24 steps**, in local terms (a sample index plus an offset in −1..1). Never worse than the best
  sample.
- **Measured accuracy** (1,000 equal steps on the uneven path, each measured by 64 chords): S = 8 0.36 %, 16 0.044 %,
  32 0.020 %, 64 0.018 % (the floor is float rounding). The default 32 meets 0.1 % with a margin; 16 does too, which
  makes the Q5 fallback cheap if the console asks for it.
- **A curve whose length overflows** (finite points far beyond the documented range) is refused at creation (found
  by the fuzz target's raw mode: the promise "a valid curve answers finite values" needs it).
- **Data fixtures in code:** the converter's `Vec3`/`MeshRef` cases and the oversized struct are local registries in
  `tools/assetc/tests/test_data_vec3.cpp` and `tests/data_assets/test_data_vec3.cpp` (the pattern of
  `test_data_convert_tables.cpp`), not files under `tests/data/data_assets/`: the messages are checked whole there.
- **The index's version:** `nnh-assetc` writes version 2 **only when a data asset references a model**; every other
  index keeps its version 1 bytes. Version 1's reserved field must stay 0; version 2 reads it as the mesh count.
- **The model catalogue** takes the packed `.nnhmesh` names (what the build's asset list holds) as well as `.gltf`/`.glb`.
- **The size limit** left `make_type`'s `static_assert`, so the compile-fail case `too_big` and its two ctests are
  gone; `tests/data_assets/test_data_vec3.cpp` checks the schema step's message instead.
- **`tween_begin` for from-to starts:** a from-to tween with no delay used to set its started flag directly; it now
  calls `tween_begin` (the same for the other kinds), so a `Quat` from-to takes the short way too.
- **`tween_quat.cpp`** is in the 3D motion source list (for `-fno-math-errno`), still reached only through
  `tween_use_quat()`.
- **The example's map** is 2D: only the top screen draws 3D (`gfx3d::draw` asserts on the bottom one), and the camera
  functions measure the top screen, so the bottom map is the middle 320 pixels of a 400-pixel orthographic picture
  (`kMapCrop`), picked with `screen_ray` of the same camera.

## Stage 7 results (PC, 2026-12-08)

- Goldens: curve `AD36DDF5`, rays `8D488E6F`, the example's self-check `394CAD74` (50,000 operations, 0 `new`, 3D off)
  — the same with `NNH_SIM_SUBNORMALS=flush` and `keep`.
- `examples/rail/tests/check.nnhs` and `bench.nnhs` PASS with `--pc`. Bench in `pc-debug` (not judged): 64 frame queries
  0.50 ms, 1,000 ray-sphere tests 0.13 ms, 64 tweens: `Vec2` 0.011 ms, `Vec3` 0.008 ms, `Quat` 0.011 ms.
- `3ds-release` and `3ds-dev` build without a warning; `rail.3dsx` (`3ds-release`) and `rail.exe` (`pc-release`)
  pass `check_release_strings.sh` (every 3DS `.elf`, `hello.elf` included, reports `dev_pause` from its DWARF before
  and after this spec: the `.3dsx` is the shipped file). `hello.3dsx` SHA-256 unchanged.
- `ctest`: `pc-debug` 427 of 427, `pc-release` 366 of 366. `nm -C` of `pc-release`: `hello` 4,120 lines (unchanged),
  `platformer` 6,537 and `tweens` 4,673: the two new lines are the Quat hook's null pointers; no curve, collision3d or
  `tween_quat` code.
- Linux (`scripts/vm_check.sh fast`, GCC 13): 4,742 unit tests (the curve and ray goldens match the PC's), ASan/UBSan
  clean (`nnh_tests`, `nnh_assetc_tests`, `nnh_tool_tests`), `fuzz_curve_ops` 2 minutes, 30,660 runs, no finding.
