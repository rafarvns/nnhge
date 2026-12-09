# Plan 037: Deterministic game-logic kit

Status: **implemented, console and Linux checks passed, budgets set** (part A, 2026-12-07, on the PC and Linux, reviewed:
[review](../../docs/reviews/2026-12-07-spec-037.md); results at the end; console: on the Old 3DS XL `probe.nnhs` passed (2026-12-09) and `check.nnhs` matched every sum and the self-check
`56A3FAFD` (2026-12-08) but failed its bench against the 0.1 ms targets; budgets set from that run (2026-12-09), the
re-run of `check.nnhs` with them passed with them on 2026-12-09; part B later). Approved 2026-12-07 (written under the maintainer's delegation with the spec's nine answers; D58 and D59
proposed for his review). **The simulator's default is flush**: the AC-8 measurement found three unit tests that differ
([report](#ac-8-report)); the maintainer decided for flush on 2026-12-09 (B0)
Spec: [spec.md](spec.md)

Branch `feat/037-deterministic-logic-kit` (worktree `nnhge-wt-gaps`), first of the chain 037 → 035 → 036 → 040 → 041
→ 039 → 038 → 042. The work is split as spec 026's was:

- **Part A (built now):** the five tools and their 3D forms, the float mode behind the contract on x86 hosts, the
  subnormal watch, `examples/determinism`, the guide and the API pages. Everything a PC and the Linux VM can prove.
- **Part B (later, listed in [tasks.md](tasks.md#part-b-later)):** the flush mode on ARM64 hosts and the `nnh doctor`
  line; the watch on the 3DS (after the console probe says whether the status flags can be read); moving the
  examples' private sums to `nnh::Checksum`, each golden shown unchanged.
- **Console checks:** `probe.nnhs` (Q2's fine points) passed on 2026-12-09; `check.nnhs` (AC-9, AC-10) matched every
  sum on 2026-12-08 and failed only its bench against the targets; the re-run with the budgets set from it passed on 2026-12-09.

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | One API; the float mode is platform work behind a new contract area; no `#ifdef` in public headers or game code |
| II 3DS constraint | ✅ | The console is the reference: the simulator copies its mode, not the reverse. Integer-only generator, hash, checksum and clock |
| III Build speed | ✅ | Six small headers, header-only except `floats`; none added to an existing public header; only `logic3d.hpp` includes `math3d.hpp`. Include cost measured (T0.2) |
| IV Event-driven | ✅ | No events: these are queries and pure functions ("query for state"). The subnormal report is a query plus one log line |
| V No hidden costs | ✅ | No heap, no exceptions, no RTTI, no global state in the helpers. The watch keeps 24 bytes in core, Debug/Development only |
| VI Spec + test first | ✅ | Every helper is pure logic with tests first; the mode has a conformance test and the before/after run of AC-8 |
| VII Small files | ✅ | One concept per header; the largest (`random.hpp`) about 150 lines |
| VIII Documented API | ✅ | Six API pages, the guide, `examples/determinism` |
| IX Clean and legal | ✅ | PCG and FNV are published algorithms written from their descriptions (no code copied); both named in `docs/REFERENCES.md` |
| X Safe by default | ✅ | Bad arguments (a zero denominator, an empty range) assert in Debug/Development and fall back to a defined result |
| XI Opt-in, never in the way | ✅ | Each header stands alone; a game that includes none pays nothing in its program. The simulator's mode is the one thing every game gets (decided, Q1) with an opt-out |
| XII Keep the promise | ⚠️ | New headers are born experimental. The simulator's default changes what existing float code does near 1e-38 on the PC: free before `v1.0.0`, measured first (AC-8), reported to the maintainer |

## Design

### Decisions

- **D58** — the kit's algorithms and shapes: PCG32, the hash from the core's finalizer constants, FNV-1a 32 with a
  feed function found by argument-dependent lookup, integer step clocks, landing smoothers, six headers.
- **D59** — the float environment: a contract area `nnh/platform/float_env.hpp`; the simulator and the engine's test
  runner flush subnormals by default; a public scope for host tests; a per-frame watch from the CPU's sticky flags.

Both are recorded in [decisions.md](../../docs/architecture/decisions.md).

### What the 3DS does (Q2, measured)

`arm-none-eabi-objdump -d libctru.a` (the installed devkitPro): `__system_initSyscalls` (the main thread) and
`initThreadVars` (every `threadCreate`) both run `mov r1, #0x3000000; vmsr fpscr, r1`. FPSCR `0x03000000` = bit 25
(default NaN) + bit 24 (flush-to-zero), rounding to nearest, all exception traps off. The engine starts no thread of
its own on the 3DS, and games that do get the same word.

| Property | 3DS (VFP11, FZ + DN) | PC with the mode (SSE, FTZ + DAZ) | Promise |
|----------|----------------------|-----------------------------------|---------|
| A result below the smallest normal float | zero | zero | same bits |
| A subnormal operand (from a file, a constant) | read as zero | read as zero | same bits |
| The sign of a flushed result | to be probed | keeps the sign of the exact result | outside until probed |
| A result that rounds up to exactly 2⁻¹²⁶ | "too small" is judged before rounding: zero (to be probed) | judged after rounding: 2⁻¹²⁶ | outside until probed |
| A NaN's bits | the default NaN `7FC00000` | sign and payload propagate; `0/0` is `FFC00000` | **outside for good**; the checksum folds NaNs |
| `double` | the same rules | the same rules (one control word) | same bits |

The three "to be probed" rows are the console spike: `DETERMINISM_DEMO=probe` logs the bit patterns of eight fixed
operations and `probe.nnhs` expects the PC's lines; a line that differs on the console is a finding for the guide's
"outside the promise" list, not a failure of the kit (FR-6 keeps its helpers far from those values).

### Public API

All six headers say `Experimental in 1.x` in their header comment and on their page.

```cpp
// <nnh/random.hpp> — includes <cstdint> only
namespace nnh {
struct Random {                                   // 16 bytes, trivially copyable, no global state
    constexpr explicit Random(std::uint64_t seed = 0, std::uint64_t stream = 0); // PCG32 seeding
    constexpr std::uint32_t next();               // the raw 32 bits
    constexpr std::uint32_t below(std::uint32_t n);            // [0, n), n >= 1, no modulo bias; "pick from N"
    constexpr std::int32_t  range(std::int32_t lo, std::int32_t hi);  // closed [lo, hi]
    constexpr float unit();                       // [0, 1): the top 24 bits x 2^-24, exact
    constexpr float range(float lo, float hi);    // [lo, hi)
    constexpr bool  chance(float p);              // unit() < p
    constexpr float sign();                       // -1.0f or +1.0f
    std::uint64_t state, inc;                     // public: a game saves and restores them
};
constexpr std::uint32_t hash(std::uint32_t seed, std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0);
constexpr float hash_unit(std::uint32_t seed, std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0); // [0, 1)
}

// <nnh/checksum.hpp> — includes <cstdint>, <cstddef>, <type_traits>, "nnh/math.hpp"
namespace nnh {
class Checksum {                                  // 4 bytes: FNV-1a 32
public:
    template <class T> constexpr Checksum& add(const T& v); // integers, enums, bool, float, double, or a type with a feed function
    Checksum& add_bytes(const void* data, std::size_t size);
    constexpr std::uint32_t value() const;
};
constexpr void nnh_checksum_feed(Checksum& c, Vec2 v);      // the pattern a game copies for its own structs
struct Hex8 { char text[9]; };                    // eight upper-case hex digits and a 0
constexpr Hex8 hex8(std::uint32_t value);         // NNH_LOG_INFO(game, "sum %s", nnh::hex8(sum.value()).text)
}

// <nnh/smooth.hpp> — includes "nnh/math.hpp"
namespace nnh {
inline constexpr float kSmoothSnap = 1e-6f;
float approach(float value, float target, float max_step);
Vec2  approach(Vec2 value, Vec2 target, float max_step);             // along the straight line
float smooth(float value, float target, float factor, float snap = kSmoothSnap);   // factor per frame, (0, 1]
Vec2  smooth(Vec2 value, Vec2 target, float factor, float snap = kSmoothSnap);     // per coordinate
float angle_difference(float from, float to);                        // radians, in (-pi, pi]
float approach_angle(float angle, float target, float max_step);     // the short way round
float smooth_angle(float angle, float target, float factor, float snap = kSmoothSnap);
}

// <nnh/step_clock.hpp> — includes <cstdint>, "nnh/math.hpp"; forward-declares Color and Transform2D
namespace nnh {
class StepClock {                                 // 16 bytes
public:
    constexpr explicit StepClock(int numerator = 1, int denominator = 1, int max_steps = 4);
    constexpr int  advance();                     // once per frame: how many logic steps to run now
    constexpr void set_rate(int numerator, int denominator = 1);   // from the next advance(); the remainder is kept
    constexpr void hold(int frames);              // hit-stop: the next `frames` answers are 0
    constexpr float alpha() const;                // [0, 1): the part of a step accumulated
    constexpr int numerator() const, denominator() const, held() const;
};
constexpr float blend(float previous, float current, float alpha);
constexpr Vec2  blend(Vec2 previous, Vec2 current, float alpha);
Color           blend(Color previous, Color current, float alpha);          // needs <nnh/gfx.hpp> at the call
Transform2D     blend(const Transform2D& previous, const Transform2D& current, float alpha); // <nnh/transform.hpp>
template <class T> struct Stepped {               // "previous and current"
    T previous{}, current{};
    constexpr void set(const T& v);               // both: a teleport is not blended
    constexpr void step(const T& next);           // previous = current; current = next
    constexpr T at(float alpha) const;            // blend(previous, current, alpha), found for T
};
}

// <nnh/logic3d.hpp> — the only header of the kit that includes "nnh/math3d.hpp"
namespace nnh {
Vec3 approach(Vec3 value, Vec3 target, float max_step);
Vec3 smooth(Vec3 value, Vec3 target, float factor, float snap = kSmoothSnap);
Vec3 blend(Vec3 previous, Vec3 current, float alpha);
Quat blend(Quat previous, Quat current, float alpha);       // nnh::nlerp: the short way, normalised
Transform3D blend(const Transform3D& previous, const Transform3D& current, float alpha);
constexpr void nnh_checksum_feed(Checksum& c, Vec3 v);
constexpr void nnh_checksum_feed(Checksum& c, Quat q);
}

// <nnh/floats.hpp> — includes <cstdint>, "nnh/build.hpp"
namespace nnh::floats {
bool flush_supported();                           // false on hosts that cannot (Q8); true on the 3DS
bool flushing();                                  // the calling thread's mode now
class FlushScope {                                // FR-14: a game's host tests, without nnh::init()
public:
    explicit FlushScope(bool flush = true);       // on the 3DS: changes nothing
    ~FlushScope();                                // restores what it found
};
struct SubnormalStats { std::uint32_t frames = 0; std::uint64_t first_frame = 0; std::uint64_t last_frame = 0; };
SubnormalStats subnormal_stats();                 // game frames whose arithmetic met a subnormal; Release: {}
bool take_subnormal();                            // "since the last call on this thread?"; Release: false
}
```

Rules worth stating once (each is on its API page):

- **Generator.** PCG32 XSH-RR 64/32: `state = state * 6364136223846793005 + inc`, output from the old state
  (xorshift 18, shift 27, rotate by the top 5 bits). `Random(seed, stream)` is the reference's seeding with
  `inc = (stream << 1) | 1`. `Random(42, 54)` must give the reference demo's first values (`0xA15C02B7, 0x7B47F409,
  0xBA1D3330, 0x83D2F293, 0xBFA4784B, 0xCBED606E`; T1.1 checks them against the published output before they
  become the golden). `below(n)` is the multiply-shift method with rejection (unbiased; usually one draw, the count
  is itself deterministic). `range(lo, hi)` for floats answers `lo` in the one case where rounding would give `hi`.
- **Hash.** `m(x)` = the core's finalizer (xor-shift 16, × `0x7FEB352D`, xor-shift 15, × `0x846CA68B`, xor-shift 16)
  written again in the public header: `hash = m(m(m(m(seed + γ) ^ a) + γ ^ b) + γ ^ c)` with γ = `0x9E3779B9`, so
  `hash(s, a)` is `hash(s, a, 0, 0)` (documented). `core/mix32.hpp` and the particle and camera streams are not
  touched or included (FR-4).
- **Checksum.** FNV-1a 32 (offset `0x811C9DC5`, prime `16777619`) over little-endian bytes. An integer, enum or
  bool is folded **by value** (changed by the review, [2026-12-07](../../docs/reviews/2026-12-07-spec-037.md)): 4 bytes
  when the value fits in 32 bits (`int32` range for signed types), else 8, so `bool`, `short`, `int`, `std::size_t`
  and `std::int64_t` holding 5 give one sum and `size_t`/`long` need no cast; plain `char` as `unsigned char`;
  a `float` as its 4 bits, a `double` as its 8, **every NaN as `7FC00000`** (or the `double`
  quiet NaN); `-0.0f` ≠ `0.0f`. Any other type needs `nnh_checksum_feed(Checksum&, const T&)` in its namespace,
  feeding members one by one; without one, `add` stops with `static_assert("feed its members one by one: ...")`, so
  a padded struct cannot be folded whole (FR-7).
- **Smoothing** <a id="smoothing"></a>. `smooth`: `next = value + (target - value) * factor`; the result is `target`
  when `|target - next| <= snap` **or** `next == value` (no progress), else `next`. `approach`: `target` when the
  remaining distance is `<= max_step`, else one step towards it. For vectors, `smooth` works per coordinate and
  `approach` along the line with one `sqrt` (correctly rounded on both systems). Angles: the difference is brought
  into (−π, π] by one multiply, a cast and a subtraction (no libm), the result is kept in (−π, π]. Documented
  input range (FR-6): values and targets 0 or 2⁻³² ≤ |x| ≤ 2³², `factor` in [2⁻¹⁶, 1], `snap` and `max_step` ≥ 2⁻³².
  Inside it no helper returns or passes through a subnormal: a sum of two floats that is not zero is at least one
  unit in the last place of the smaller operand, and every product has both factors above 2⁻⁶³. A property test
  checks this with the sticky flags (`take_subnormal()` stays false over 100,000 random inputs).
- **Step clock.** Integers only: `advance()` adds the numerator to an accumulator, answers
  `accumulator / denominator` capped at `max_steps` (steps above the cap are dropped) and keeps the rest. Rate 3/10
  steps on frames 4, 7, 10, 14, 17, 20, … (30 per 100). `set_rate` rescales the accumulator
  (`acc * new_den / old_den`, rounded down) and is seen by the next `advance()`. `hold(n)`: the next n answers are 0
  and the accumulator stands; a second hold during a hold keeps the longer one. Numerator 0..65535, denominator
  1..65535 (0 asserts and counts as 1). The clock knows nothing about the engine's frames: it moves when asked
  (FR-9), so spec 030's pause needs no code here.
- **Blend.** `previous + (current - previous) * alpha`, per field; `Color` per channel, rounded to nearest; a
  `Quat` by `nnh::nlerp` (the short way round, normalised), **the rule spec 042's `Quat` tween uses too**; a
  transform's rotation the short way for 2D angles. `Stepped<T>::at` finds `blend` for `T` by argument-dependent
  lookup, so the 3D overloads of `logic3d.hpp` work without `step_clock.hpp` knowing them.
- **Floats.** `FlushScope` and the queries go through the contract. `subnormal_stats()` counts **game frames**
  (paused ticks of D52 are read and dropped). With the mode on, the CPU reports a flushed result but not a
  subnormal operand it read as zero; with the mode off it reports both. The page says which.

### Events introduced

None. The report is a query (`subnormal_stats()`) and one warning line on channel `app`:
`frame 384: a float result was too small for the 3DS and became 0 (see docs/guides/determinism.md)`.

### Files

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `engine/core/include/nnh/random.hpp` | new | `Random`, `hash`, `hash_unit` (inline, `constexpr`) |
| `engine/core/include/nnh/checksum.hpp` | new | `Checksum`, the feed rule, `Hex8`/`hex8` |
| `engine/core/include/nnh/smooth.hpp` | new | `approach`, `smooth`, the angle forms (inline) |
| `engine/core/include/nnh/step_clock.hpp` | new | `StepClock`, `blend`, `Stepped<T>` |
| `engine/core/include/nnh/logic3d.hpp` | new | the `Vec3`/`Quat`/`Transform3D` forms |
| `engine/core/include/nnh/floats.hpp` | new | `FlushScope`, the queries; empty inlines in Release |
| `engine/core/src/logic/blend_values.cpp` | new | `blend` for `Color` and `Transform2D` (keeps `gfx.hpp` and `transform.hpp` out of the header) |
| `engine/core/src/logic/blend3d.cpp` | new | `blend` for `Quat` and `Transform3D` (calls `nlerp`) |
| `engine/core/src/floats/float_scope.cpp` | new | `FlushScope`, `flushing`, `flush_supported` over the contract |
| `engine/core/src/floats/subnormal_watch.{hpp,cpp}` | new | the per-frame count, the once-per-run warning, `take_subnormal` (Debug/Development) |
| `engine/core/src/app/app.cpp` | changed | one `if constexpr (build::kDevToolsEnabled)` call at the start of a game frame and one on a paused tick; the "no flush on this host" line at init |
| `engine/core/contract/nnh/platform/float_env.hpp` | new | the contract: mode get/set/restore, flags, warning policy |
| `engine/platforms/shared/float_env_host.cpp` | new | x86 `MXCSR` (FTZ bit 15, DAZ bit 6; flags UE bit 4, DE bit 1); other hosts: unsupported. Used by `pc` and `fake` |
| `engine/platforms/pc/src/float_env_pc.cpp` | new | `NNH_SIM_SUBNORMALS`, `NNH_SIM_SUBNORMAL_WARN`; applies the mode in `init`, restores it in `shutdown` |
| `engine/platforms/pc/src/app_pc.cpp` | changed | two calls into the file above |
| `engine/platforms/fake/src/float_env_fake.cpp` | new | the host mode; the policy set by tests (`nnh/platform_fake.hpp`) |
| `engine/platforms/3ds/src/float_env_3ds.cpp` | new | always flushing: set/restore do nothing, flags 0, policy off (the watch is part B) |
| `engine/core/CMakeLists.txt`, the three platforms' `CMakeLists.txt` | changed | explicit source lists |
| `tests/framework/test_main.cpp` | changed | the run is flushed unless `NNH_SIM_SUBNORMALS=keep` (prints the mode in its last line) |
| `tests/random/`, `tests/checksum/`, `tests/smooth/`, `tests/step_clock/`, `tests/logic3d/`, `tests/floats/` | new | unit tests, mirroring the headers |
| `tests/platform_conformance/test_float_env.cpp` | new | AC-6 against every platform |
| `tests/compile/kit_without_3d.cpp` | new | AC-5: includes the five headers other than `logic3d.hpp`, uses one thing of each, then defines its own `struct nnh::Vec3 {}` — a redefinition error if any of them brought the 3D math header |
| `tests/compile/checksum_padded_struct.cpp` + a ctest `WILL_FAIL` | new | AC-4: folding a padded struct does not compile |
| `examples/determinism/` | new | `main.cpp`, `determinism_scene.{hpp,cpp}`, `star_field.{hpp,cpp}`, `self_check.{hpp,cpp}`, `bench.cpp`, `fp_probe.{hpp,cpp}`, `subnormal_walk.cpp`, `tests/check.nnhs`, `tests/probe.nnhs`, `tests/subnormals.nnhs`, `CMakeLists.txt` |
| `docs/api/random.md`, `checksum.md`, `smooth.md`, `step-clock.md`, `logic3d.md`, `floats.md` | new | API pages |
| `docs/guides/determinism.md` | new | FR-17 |
| `docs/api/simulator.md`, `time.md`, `transform.md`, `camera.md`, `collision.md`, `tween.md`, `math3d.md`, `particles.md`, `stability.md` | changed | the mode and its variables; links to the guide instead of each page's own subnormal note (AC-11); six rows |
| `docs/architecture/platforms.md`, `foundation.md`, `decisions.md` | changed | the contract area; D58, D59 |
| `docs/REFERENCES.md`, `CHANGELOG.md`, `docs/ROADMAP.md`, `CLAUDE.md`, `specs/README.md` | changed | as usual |

`.cpp` files stay under 200 lines; the example's largest is the scene (about 180).

### Data and memory

| Thing | Size | Where |
|-------|------|-------|
| `Random` | 16 B | the game's |
| `Checksum` | 4 B | the game's |
| `StepClock` | 16 B (numerator, denominator, accumulator, held, cap) | the game's |
| `Stepped<T>` | 2 × `sizeof(T)` | the game's |
| The watch | 24 B static (count, first, last, warned flag) | core, Debug/Development only |
| Heap | none | — |

Time targets on the Old 3DS XL (AC-10; budgets set from the console run): 1,000 `Random::next()` < 0.1 ms, 1,000
`smooth` < 0.1 ms, 1,000 `Checksum::add(float)` < 0.1 ms, `StepClock::advance()` not measurable. Measured on
2026-12-08 (`examples/determinism` bench, Development): 0.095, 0.32, 0.40 and 0.057 ms; **budgets accepted by the
maintainer on 2026-12-09: 0.12, 0.40, 0.50 and 0.08 ms**. PC: reading and
clearing the flags is two instructions per frame.

Program size: a game that includes nothing gets nothing in Release (`hello.3dsx` of `3ds-release` byte-identical, a
stage guard). Debug/Development games gain the watch (target < 400 B). The PC platform library grows by the mode
(about 200 B) in every flavor: `pc-release` `hello` changes once, by that; recorded.

### The frame and the mode

```
platform::init()            pc: applies the mode to the calling thread (flush unless NNH_SIM_SUBNORMALS=keep)
nnh::init()                 Debug/Development: logs once when the host cannot flush; the watch resets
nnh::frame()   game frame:  flags = platform::float_flags_take()   -> belong to the frame that just ended
                            count it, warn (policy once | all | off), then the frame runs as today
               paused tick: flags taken and dropped (the overlay's arithmetic is not the game's)
platform::shutdown()        pc: restores the thread's previous mode
```

The mode is per thread. The simulator's audio callback thread (SDL) keeps the host's mode: the software mixer's
output is not part of any checksum, and on the console mixing is the DSP's. A game that starts its own threads on
the PC uses `FlushScope` in them; the guide says so. The contract functions of `float_env.hpp` are the one area
callable **before** `platform::init()` (they touch only the CPU's control word); the header says so.

### Platform work

- **pc:** `float_env_pc.cpp` + the shared host file. x86-64 and 32-bit-with-SSE: `_mm_getcsr`/`_mm_setcsr`. Any
  other host: `float_flush_supported()` false, set and restore do nothing, flags 0.
- **3ds:** `float_env_3ds.cpp`: supported and always on; nothing set (libctru did), flags 0 and policy off in part A.
  Unreferenced in Release, so it is not linked there.
- **fake (tests):** the shared host file; `nnh::platform_fake::set_subnormal_warning(policy)` for the watch tests.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1 | `tests/random/test_random.cpp`: goldens of fixed seeds and of the reference pair (42, 54); `below`/`range` bounds reached and never passed over 100,000 draws; a copy continues identically; everything also evaluated in `constexpr` (`static_assert`) so compile time and run time agree |
| FR-2 | `tests/random/test_hash.cpp`: goldens for one, two and three integers; `hash_unit` in [0, 1) over 100,000 inputs; `hash(s, a) == hash(s, a, 0, 0)` |
| FR-3 | the same goldens under GCC 13/14, clang 18, 32-bit and `-O0`/`-O2` (`vm_check.sh final`); on the 3DS through the example's self-check sum (pending) |
| FR-4 | stage guards: `particles: PASS C5EF1A84`, `camera: PASS 5201E6CF` and every other golden unchanged (AC-2); `git diff` shows `core/mix32.hpp` and `particle_random.hpp` untouched |
| FR-5, FR-6 | `tests/smooth/`: the game's reproduction (0.65 → 0, factor 0.2, 1,000 frames: lands, never subnormal, stays); `Vec2`; an angle across ±π; `approach` never passes; no progress near 1,000 lands; the property test with the flags; every sequence run under `FlushScope(true)` and `(false)` and compared bit for bit. `tests/logic3d/` for `Vec3` |
| FR-7, FR-8 | `tests/checksum/`: a golden for a fixed list; another order, another sum; `-0.0f` vs `0.0f`; two different NaNs, one sum; `add_bytes` equals the same bytes fed as integers; `hex8(0x6056F862)` is `6056F862`, `hex8(0x1A)` is `0000001A`; the padded-struct compile-fail ctest |
| FR-9, FR-10 | `tests/step_clock/test_step_clock.cpp`: 3/10 over 100 frames = 30 steps on the documented frames; rate 0 → 0; rate 2 → 200; rate 100 → the cap each frame; a rate set after frame 10's `advance()` shows in frame 11's; a 12-frame hold delays every later step by 12; hold during hold; `constexpr` evaluation |
| FR-11 | `tests/step_clock/test_blend.cpp`, `tests/logic3d/test_blend3d.cpp`: `alpha()` in [0, 1); a blend lies between its steps; `Color` rounding; `Quat` the short way and unit length; `Stepped<T>` with a 2D and a 3D type |
| FR-12 | the example: a world clock at 3/10 drives a `TweenSet` and the stars, a second clock the cursor; documented on the page |
| FR-13 | `tests/platform_conformance/test_float_env.cpp`: with the mode on, `volatile` 1e-20f × 1e-20f is exactly 0 and a subnormal operand adds as 0; the simulator applies it at `init` (a pc test reads `floats::flushing()` after `nnh::init()`, and with `NNH_SIM_SUBNORMALS=keep`) |
| FR-14 | `tests/floats/test_flush_scope.cpp`: no `nnh::init()`; on inside the scope, the previous mode after it; nested scopes |
| FR-15 | `tests/floats/test_subnormal_watch.cpp` on the fake platform: a frame that underflows is counted with its frame number; one warning under `once`, one per frame under `all`, none under `off`; paused ticks not counted. The ctest `determinism_subnormals` runs `tests/subnormals.nnhs` in the simulator (the walk warns with its frame, the `smooth` run does not). Release: `floats` tests compile with empty results; `scripts/check_release_strings.sh` on `pc-release` and `3ds-release` `determinism` finds no "too small for the 3DS" |
| FR-16 | T0.3 and T6.1: the full `ctest` of `pc-debug` and `pc-release` and every example's check script, run with `NNH_SIM_SUBNORMALS=keep` and with the default, on Windows and on the Linux VM; the two result lists compared; differences reported below before the default is kept |
| FR-17 | `docs_tool.py check` (links); AC-11's links present (a grep in T8.4) |
| AC-5's compile check | `tests/compile/kit_without_3d.cpp`, built with the tests |
| AC-9, AC-10 | `nnh run determinism --pc --script examples/determinism/tests/check.nnhs` on Windows and the VM; on the console (2026-12-08) every sum matched and the bench missed the targets; the re-run with the budgets passed 2026-12-09 |

### AC-8 report

Measured 2026-12-07 on Windows (WinLibs GCC, `pc-debug` and `pc-release`) and on the Linux VM (GCC 13, clang 18
ASan/UBSan). "Before" is the tree without this spec; "keep" and "flush" are the tree with it, without the mode and
with `NNH_SIM_SUBNORMALS=flush`.

| Run | Result |
|-----|--------|
| before, `pc-debug`: full `ctest` and the check script of every example (25) | 402 of 402 passed; the scripts' result lines kept |
| keep, `pc-debug`: the same, plus this spec's tests | 412 of 412 passed; **every script line identical** to before |
| flush, `pc-debug`: the same (without the `consumer` labels, which build other trees) | **`unit` and `unit_reverse` fail** (three tests, below); every other test passes; **every script line identical** to before: no example golden moves |
| keep / flush, `pc-release` (without the `consumer` labels) | 352 of 352 / the same two fail (two tests: the save dump is Debug/Development only) |
| Linux VM, GCC 13 and ASan/UBSan: `nnh_tests` keep / flush | 4214 tests, 0 failures / the same three tests fail (32 checks) |
| Linux VM: the example's `check.nnhs` keep and flush, `probe.nnhs` and `subnormals.nnhs` flush | `nnh: PASS`, the PC's sums |

**The differences (flush only), all in unit tests that feed subnormal values on purpose:**

1. `order_keys_order_finite_floats_as_the_floats_compare` (`tests/collision/test_box_keys.cpp`): its value list holds
   ±1.4e-45. With the mode on a float comparison reads them as zero (`-tiny < 0` is false) while the integer order
   key still orders them, so "the key orders as the floats compare" is false for those pairs. On the console the
   comparison behaves the same way: the test states a PC-only fact for subnormals (the page already says boxes of
   subnormal size are not guaranteed identical).
2. `bit_tests_match_finite_and_greater_than_zero` (the same file): the same list against `> 0` computed by the FPU.
3. `save_golden_files_dump_to_their_committed_text` (`tests/saves/test_golden.cpp`, Debug/Development): the dump's
   text of a golden save that holds a subnormal float differs when the float is read with the mode on.

**So, by the rule decided in Q1, the default is `keep`** (the constant `kFlushByDefault` in
`engine/platforms/pc/src/float_env_pc.cpp`, and its twin for the test runner in `tests/framework/float_mode.cpp`),
and the mode is asked for with `NNH_SIM_SUBNORMALS=flush`. The warning of FR-15 is on by default in either mode, so
the bug the spec exists for is still reported without anyone asking. Recommendation for the maintainer: change the
three tests to state what holds on the console (skip subnormals in the two collision lists, or run them under
`FlushScope{false}`; decide what the save dump should print for a subnormal), then flip the two constants and the
test `simulator_default_keeps_for_now`.

**Decided by the maintainer (2026-12-09): flush is the default (B0).** Both constants are `true`; the two collision
tests and the save-dump test state the PC's facts under `nnh::floats::FlushScope{false}`; the conformance test is now
`simulator_default_flushes`; `NNH_SIM_SUBNORMALS=keep` keeps subnormals for a run.

**Other findings of the runs:**

- `examples/hierarchy`'s check script now shows the warning at frame 1544, in both modes, during its bench's keep-world
  reparenting phase: something there computes a value too small for a float. Its sums and verdicts are unchanged.
  Not looked into here (a non-goal: the engine's float math is not changed by this spec).
- `nnh run --pc --script` does not start on the same frame every run (frame 4 or 5 here): sum lines counted from the
  program's start differed by a frame between runs. The example counts frames from a button press (`tap A`); the
  guide says so.
- When a script fails while inputs sent ahead are still pending, `nnh` printed `FAIL` and then did not exit, with the
  simulator still running (seen twice, both with a failing `expect` early in `check.nnhs`; a failure at the script's
  end exits as it should). Not looked into here.

## Part A results (2026-12-07)

### Stage 0 (baseline)

- `ctest` `pc-debug`: 402 of 402 (2,559 s with the `consumer-full` builds). `3ds-release` `hello.3dsx`: 247,404 bytes,
  SHA-256 `3e8ecc56bfcafb4f6ae3bc3a5dde649a31e2a1c03d7e5baee984e67d5c92312d`. `pc-release` `hello.exe`: 285,373 bytes
  (text 134,588), 3,001 symbols. The full `pc-release` `ctest` was run after the change only (keep and flush), not
  before: the Debug run is the "before" of AC-8, and Release logs no result lines.
- Include cost (T0.2; best of five `g++ -O2 -c` of an empty file plus one include, measured while another job ran,
  about ±20 ms): nothing 490 ms, `<cstdint>` 485, `nnh/math.hpp` 487, `<type_traits>` 515, `<bit>` 543. So
  `checksum.hpp` reads float bits with `__builtin_bit_cast` (GCC, clang and MSVC have it) and does not include `<bit>`.
  The kit's headers: `random.hpp` 510, `checksum.hpp` 561, `smooth.hpp` 490, `step_clock.hpp` 507, `floats.hpp` 484,
  `logic3d.hpp` 557.

### Refinements found while building

- **`Random::range(int, int)`**, not `std::int32_t`: on the 3DS `std::int32_t` is `long`, and `rng.range(1, 6)` was
  ambiguous with the float form (found by the 3DS build; `int` is 32 bits on every target, checked by a
  `static_assert`).
- PCG32's reference values (42, 54) quoted in this plan are right: the implementation written from the algorithm's
  description gives them, at compile time and at run time; seed 0, stream 0 gives `E4C14788 379C6516`. The other
  goldens of `Random` and `hash` were computed by a second implementation (Python) before being written into the tests.
- `step_clock.hpp` includes `<nnh/assert.hpp>` (a bad rate asserts, constitution X) besides `<cstdint>` and `math.hpp`;
  `StepClock::max_steps()` added. Most helpers are `constexpr` (the plan's block shows some without it).
- **The watch is finer than one take per frame**: `subnormal_watch_frame` (start of `nnh::frame()`: the game's code of
  the frame that ended), `_drop` (after the engine's drawing, and after the platform's work and paused ticks),
  `_keep` (after scene changes). Four calls in `app.cpp`, all in Debug/Development branches. So a warning means the
  game's own arithmetic, not SDL's or the engine's drawing. `take_subnormal()` and the frame count share the flags
  without hiding anything from each other.
- With `NNH_SIM_SUBNORMAL_WARN=off` nothing is counted either (the contract's `Off`).
- Two warning texts: `... a float result was too small for the 3DS and became 0 ...` (flushing) and `... a float was
  too small for the 3DS, which reads it as 0 (a subnormal; ...)` (not flushing, or a subnormal operand).
- **3DS**: `float_flags_take()` reads and clears FPSCR's cumulative bits UFC and IDC (inline `vmrs`/`vmsr`), with the
  warning policy `Off`: only `take_subnormal()` sees them, and the probe's line `probe: flags seen` answers part B's
  question. Unverified until the console run.
- The fake platform's policy is `Off` after `reset()` (the engine's other tests log nothing new); tests set it, add
  flags (`add_float_flags`) and simulate the platform's own arithmetic (`set_float_flags_per_begin_frame`).
- The test runner's mode is registered by `tests/framework/float_mode.cpp`, listed in the executables that link a
  platform (`nnh_tests`, the conformance tests): `nnh_test_framework` is also linked by tools that have no platform.
  The summary line ends with `(subnormals kept)` or `(subnormals flushed)`.
- The probe logs one line per frame (a script's `expect` window starts after the previous match's frame) and gained
  three lines: an exactly representable tiny product, a tiny `double` product, and `flags seen`. Its "rounds up to
  the smallest normal" operands are `0x3F000001 × 0x00FFFFFE` (the first choice, `0x00FFFFFF × 0.5`, is exact: no
  rounding).
- The simulator's answers to the probe (x86, flush): tiny product `00000000`; tiny negative product `80000000`; rounds
  up to the smallest normal `00800000`; subnormal operands `00000000`; `0/0` `FFC00000`; NaN payload + 1 `7FC01234`;
  flags seen 1.
- The example: A starts a new run (the sums count frames from the press); `DETERMINISM_DEMO=walk` runs the raw walk,
  then the smooth one. The raw walk is warned about at **frame 384**; it ends on bits `01874D98` when flushing (the
  step became zero, the value stands) and on `00000002` when not: the divergence FB-020 described, now visible on a PC.
- `scripts/check_release_strings.sh` knows the watch's texts and symbol.
- Not done as planned: T8.6's `vm_check.sh final` and T8.7's independent review belong to the next step of the chain;
  `vm_check.sh fast` was run instead (GCC 13, clang ASan/UBSan), plus the example's scripts and the flush run there.

### Goldens and numbers

| Thing | Value |
|-------|-------|
| The example's self-check (100,000 operations) | `56A3FAFD` (Windows GCC Debug and Release, Linux GCC 13, clang ASan; flushed and kept) |
| The smoothing sequences' sum (`tests/smooth/test_smooth_flags.cpp`) | `E6E513E9`, flushed and kept; the CPU's flags stay clear over 100,000+ calls in both modes |
| `check.nnhs` sums (frames 60, 120, 180, 240 of a run) | `A8298A1B`, `88874A74`, `3FA0352A`, `5114D01C` (Windows and Linux, flushed and kept) |
| `smooth(0.65 → 0, 0.2)` | lands on frame 60 |
| Every earlier golden (particles `C5EF1A84`, camera `5201E6CF`, queries, prefabs, hierarchy, pathfinding, transitions, ui, live, models, stereo, saves, localization, the platformer replay) | unchanged, in both modes |
| `3ds-release` `hello.3dsx` | byte-identical to stage 0 (the same SHA-256) |
| `pc-release` `hello.exe` | 288,670 bytes (+3,297; text +1,032): the platform's float mode, 13 functions; nothing of core |
| `determinism.3dsx` | 294,996 bytes (`3ds-release`), 371,356 (`3ds-dev`) |
| 3DS builds | `3ds-release` and `3ds-dev`, every example, no warning |
| PC bench (`pc-debug`, not judged): 1,000 calls | `Random::next` 0.009 ms, `smooth` 0.019 ms, `Checksum::add(float)` 0.029 ms, `StepClock::advance` 0.021 ms |
| Sizes | `Random` 16 B, `Checksum` 4 B, `StepClock` 16 B |

## Risks and alternatives

- **The default changes a golden (FR-16).** The engine's modules already avoid subnormals by design (particles,
  math3d, tweens say so), so none is expected. If one moves: report, keep the default `keep`, ask the maintainer.
- **x86 and ARM flush differently at the edge** (sign of the zero, the 2⁻¹²⁶ rounding case). Unknown until the
  probe runs on the console. The kit's helpers stay ≥ 2³⁰ times above that edge, and the guide tells a game to
  treat anything below 1e-30 as zero itself. If the probe shows a difference the simulator could remove cheaply,
  that is a part B task; otherwise it is a line in the guide.
- **Compile-time float folding** ignores the run-time mode on every system: `constexpr float tiny = 1e-20f * 1e-20f`
  is a subnormal constant on the PC and on the 3DS alike, read as zero by arithmetic but not by a checksum of its
  bits. The guide lists it; `tests/floats` has one case that documents what the compiler does.
- **The sticky flags see libm too** (`expf(-200)` underflows by design). The warning names the frame, not the
  culprit; "once per run" keeps it quiet, and the guide explains how to find the line (`take_subnormal()` around
  suspects in a host test).
- **PCG32's reference values quoted here are from memory**: T1.1 must compare them with the published demo output
  and, if they differ, trust the publication and fix this plan.
- **`-ffp-contract` and `-march=native`** would fuse multiply-adds on a PC and break the smoothers' bit promise;
  the engine's presets set neither, and the guide lists the options a game must not turn on (`-ffast-math`,
  `-Ofast`, `-funsafe-math-optimizations`, `-march=native`/`-mfma`, `-mfpmath=387`).
- **Alternatives rejected.** The mode in core with CPU `#if`s (platform code belongs behind the contract). A
  generator made from `mix32` over a counter (period 2³², never tested as a sequence). `Checksum::add` for whole
  structs through `std::has_unique_object_representations` (false for every `float`). A `.nnhs` command (Q6). A
  time scale inside `TweenSet` (non-goal). Vector `smooth` by distance (needs squares of tiny numbers: the very
  underflow the helper exists to avoid).

## Constitution Check (after design)

Unchanged from the first table, with three notes. **I**: the contract gains one area with a stated exception (its
functions may be called before `init`); public headers have no platform `#if`. **XI**: the one thing imposed on
every game is the simulator's default mode; it makes the PC behave as the console the game ships on, has an opt-out,
and is measured before it stays (FR-16). **XII**: the six headers are experimental; the sequences of `Random` and
`hash` and the checksum's fold rules become promises only when a changelog entry declares them stable; the default
mode is listed under "For the maintainer" in the spec so it is seen before `v1.0.0`.
