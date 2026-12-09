# Plan 038: Measuring a frame

Status: approved 2026-12-08 (written under the maintainer's delegation of specs 035–042; decisions D70, D71); **part A implemented 2026-12-08, console and Linux checks passed** (console 2026-12-08/09); [reviewed](../../docs/reviews/2026-12-07-spec-038.md) and checked on Linux (final pass) the same day
Spec: [spec.md](spec.md) · Tasks: [tasks.md](tasks.md)

**Part A** is built now, on the PC, the Linux VM and in the 3DS code: the frame meter and its verdict (FR-1 – FR-3), the
headroom probe and the busy load (FR-4 – FR-7), the frame's parts, scopes by name and the submissions test (FR-8 –
FR-10), the overlay's Frame page (FR-11), the `operator new` count (FR-12), VRAM with the engine's targets (FR-13), the
model report (FR-14) and Release (FR-17), with the examples' modes and the console scripts. Its console run (AC-2,
AC-4, AC-5 with the Q1 spike, AC-7 and AC-8, AC-10 on the console) passed on the Old 3DS XL (2026-12-08/09). **Part B** is FR-15 and FR-16: one console
session that runs the named bench cases with part A's probe and writes the numbers into the "Costs" sections
(AC-11); planned here, done after part A's console run.

The branch `feat/038-measuring-a-frame` stacks on spec 039's part A (specs 035, 036, 037, 040, 041 and 039 are present:
spec 040's `Stats3D::submissions`, spec 039's `gpu_wait_if_between_frames`).

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | One API. The meter's rule, the probe's search, the parts' arithmetic and the overlay page are core code; the platforms gain three small contract queries (the GPU's time of the last frame, whether frame times are judged, bytes held outside `nnh::mem`), each with an "unknown"/0 answer, read through capability queries, no `#ifdef` in public headers |
| II 3DS constraint | ✅ | The meter is 56 bytes, the probe's state ~120 bytes, the stamps and parts ~80 bytes, the Frame page's counters ~32 bytes: no allocation. Four clock reads a frame in Debug/Development (measured on the console and stated, constraint V) |
| III Build speed | ✅ | Additions to `<nnh/profile.hpp>` (includes `nnh/build.hpp`, `nnh/time.hpp`, `<cstddef>` only) and two lines in `<nnh/memory.hpp>`; one concept per new `.cpp` in `src/measure/` |
| IV Event-driven | ✅ | No events: the meter, the probe's result, the parts and the counts are queried (state); the probe's end is a log line and a remote record |
| V No hidden costs | ✅ | The probe never runs unless asked; the busy load runs only while a probe runs or when the game calls it; the `new` count only when the game opts in; the meter's cost per frame is measured (AC-12 for Release) |
| VI Spec + test first | ✅ | The slot rule, the verdict, the line, the probe's search, the parts' split, the scope lookup and the counters are pure or fake-platform tests first; the wire and the script parser are pure; hardware by the examples and the console scripts |
| VII Small files | ✅ | `src/measure/` with one concept per file (rule, meter, stamps, parts, search, run, busy, news, page); `remote/probe_wire.*`, `remote/remote_probe.cpp`; `tools/nnh/src/remote/script_probe.cpp`; `tools/assetc/src/mesh_report.*` |
| VIII Documented API | ✅ | Header comments; `docs/api/profile.md` (meter, verdict, probe, parts, scopes, `new`), `memory.md` (what each region counts), `gfx3d.md` (submissions; part B's numbers), the testing guide (`headroom`), `docs/guides/models.md` (the report), the examples' modes |
| IX Clean and legal | ✅ | Own code; citro3d's public `C3D_GetDrawingTime` |
| X Safe by default | ✅ | Nothing in Release: no stamps, no probe, no load, no hook, no remote message handled; a probe message on a Release build is never read (no remote there). The busy load is capped (≤ 100 ms per call, asserted); the probe's load is capped by its `max` (≤ one slot) |
| XI Opt-in, never in the way | ✅ | A game that calls nothing pays four clock reads a frame in Debug/Development and nothing in Release; `COUNT_NEW` is a keyword; the meter's arithmetic is linked only when called |
| XII Keep the promise | ✅ | Additive: the new parts of `<nnh/profile.hpp>` and `<nnh/memory.hpp>` are born experimental (the stability page's class for parts of headers); the `.nnhs` line and the typed command stable from their release (Q12); `region_stats(Vram)` on the console changes from 0 to the true number (a changelog line, spec Constraint XII) |

## Design

### Decisions

- **D70 (new):** the frame meter and the headroom probe. Frame times are the intervals between two points right after
  the platform's wait for the display (the *present points*), rounded to whole display slots: slots lost = slots − 1,
  a stall is ≥ 3 slots, a late frame rounds to 1 but is > 2 % over. The verdict is "measured only" in the simulator
  and in Debug builds, judged on the console in Development and Release, judged anyway when strict. The probe adds a
  calibrated busy load right after the present point, in game frames and paused ticks alike, and searches the largest
  load on a grid that a window still holds, then confirms it. See
  [decisions.md](../../docs/architecture/decisions.md).
- **D71 (new):** what the stats miss: the frame's parts from four core stamps plus the platform's optional GPU time,
  split by pure arithmetic; `operator new` counted by an opt-in engine source or the game's own replacement, both
  through one public function; bytes a platform holds outside `nnh::mem` added to the region's stats under the engine
  tag `targets`; a report file per converted model.
- D28 holds (one message and one record, additive in version 1, sent only after the message in the attachment). D52
  holds (the probe's load point is in paused ticks too; paused ticks are display frames for the probe, not game
  frames for the meter). D47 holds (the stamps don't move a wait). D57 holds (experimental parts of stable headers).

### The answers in short

Q1 core stamps always, the GPU's time from citro3d when the platform has it; the spike (2026-12-09) found it usable. Q2 whole slots, stall ≥ 3,
late > 2 %, pass = no slot lost. Q3 in the engine. Q4 opt-in `COUNT_NEW` or `note_new()`. Q5 counted, tag `targets`.
Q6 now, the Frame page. Q7 documented, not stable. Q8 a report file per model. Q9 one spec, part B = Costs. Q10
measured only in the simulator and Debug; strict judges. Q11 the arithmetic in every build, the instruments not in
Release. Q12 stable from their release.

### The frame's timeline

```
 nnh::frame()                                                          nnh::frame()
 │ ①close_frame: gfx_submit … end_frame ② │ poll, input, dev │ ③begin_frame (wait) ④ │ load? │ events │ game update+draw │ ①'
 └──────── submit ────────────────────────┴──── engine ──────┴──────── wait ─────────┴───────── game ─────────────────┘
```

- ① `frame()` entry (before `close_frame`), ② after `platform::end_frame()`, ③ before `platform::begin_frame()`, ④ after
  it: the **present point**. In a paused tick the same ③ and ④ are taken around its `begin_frame`, and ①/② around its
  replay and `end_frame`.
- The parts of frame *n* (from present point *n−1* to present point *n*): **game** = ①ₙ − (④ₙ₋₁ + load), counting the
  game's update and draw and the engine's event dispatch (a game's scopes say more; the load is subtracted and
  reported apart); **submit** = ② − ①; **engine** = ③ − ②; **wait** = ④ − ③; **load** = the probe's busy time this
  frame. With the platform's GPU time `g` of the frame submitted at ②: **gpu_wait** = clamp(② + g − ③, 0, wait),
  **idle** = wait − gpu_wait; without it, gpu_wait = 0, idle = 0 and the wait stays one part (`gpu_measured` false).
  The parts add up to the interval ④ₙ − ④ₙ₋₁ exactly (AC-5).
- The meter's interval is ④ₙ − ④ₙ₋₁. In Release none of the stamps is taken (`if constexpr`).

### Public API

`<nnh/profile.hpp>` gains an experimental section (the existing scope API unchanged; includes stay `nnh/build.hpp`,
`nnh/time.hpp`, plus `<cstddef>`):

```cpp
namespace nnh::profile {

// ---- Experimental (spec 038, D70, D71) ---------------------------------------------------------------------------

/// One display refresh as the meter counts it: 1/59.83 s, the 3DS's (the PC's 1/60 s rounds to the same slots).
inline constexpr Duration kDisplaySlot{16'714'000};
/// The longest line FrameMeter::format() writes (fits a log message).
inline constexpr int kMeterLineChars = 120;

enum class Verdict : std::uint8_t {
    None,          ///< no frame measured
    Pass,          ///< judged: no slot lost
    Fail,          ///< judged: at least one slot lost
    MeasuredOnly,  ///< not judged here (the simulator, a Debug build): passes
};

/// What a meter counted (FR-1).
struct MeterCounts {
    int frames = 0;      ///< measured
    int skipped = 0;     ///< left out by skip()
    int slots = 0;       ///< display slots the measured frames took
    int slots_lost = 0;  ///< refreshes without a new picture (slots - frames)
    int late = 0;        ///< one slot, but more than 2 % over it: reported, not judged
    int stalls = 0;      ///< frames of 3 slots or more (their lost slots count too)
    Duration worst{};
    Duration total{};
    Duration average() const;
};

struct MeterSettings {
    bool strict = false; ///< judge here too (the simulator, Debug)
};

/// A frame meter (FR-1, FR-2): a value the game owns. update() once per frame reads the engine's last frame interval
/// (Debug/Development; nothing in Release); add() takes a given time (any build). 56 bytes, no allocation.
class FrameMeter {
public:
    explicit FrameMeter(MeterSettings settings = {});
    void start();               ///< counts from the next update()/add() (a reset too)
    void stop();                ///< keeps the counts
    void reset();
    bool running() const;
    void skip(int frames);      ///< leave out the next `frames` frames (a screenshot, a load, a log burst)
    void update();              ///< the engine's last frame interval (FR-1); Release: nothing
    void add(Duration frame);   ///< one frame of `frame` (pure; any build)
    const MeterCounts& counts() const;
    Verdict verdict() const;    ///< D70's rule: judged when strict or frames_judged()
    bool passed() const;        ///< Pass or MeasuredOnly
    /// "<label>: 600 frames, 0 slots lost, 2 late, 0 stalls, worst 17.4 ms, avg 16.7 ms: 60 Hz PASS"
    /// ("... 60 Hz PASS (measured only)", "... 60 Hz FAIL", "... no frames"). @return the length (< kMeterLineChars).
    int format(char* out, std::size_t size, const char* label) const;
};

/// Whether 60 Hz is judged here (FR-2, Q10): the console in Development and Release builds. False in the simulator
/// and in Debug builds (meters and probes there are "measured only" unless strict).
bool frames_judged();

/// The engine's last frame interval, between two present points (Debug/Development; Release: 0).
Duration last_frame_interval();

// ---- Headroom (FR-4 – FR-7) ----

struct HeadroomDesc {
    int window = 60;              ///< frames per trial (10..600)
    int settle = 10;              ///< frames skipped after each load change (0..120)
    Duration grid{250'000};       ///< the load's step (50 µs .. 2 ms)
    Duration max{16'000'000};     ///< the largest load tried (≤ one slot)
    int confirmations = 2;        ///< extra windows the result must hold (0..5)
    bool strict = false;          ///< judge here too
};

enum class HeadroomState : std::uint8_t { Idle, Running, Done, Inconclusive, Cancelled };

struct HeadroomResult {
    HeadroomState state = HeadroomState::Idle;
    Duration headroom{};   ///< the largest load that held (a multiple of grid); 0 with `losing` when none did
    Duration grid{};
    bool losing = false;   ///< the frame lost slots without any load
    int confirmations = 0; ///< windows that held at `headroom` after the search
    int windows = 0;       ///< trials run
    int frames = 0;        ///< display frames the probe took (paused ticks included)
    Verdict verdict = Verdict::None; ///< MeasuredOnly where not judged and not strict
};

/// Starts a probe (FR-4): from the next frame, a busy load right after each present point, searched and confirmed.
/// Ends by itself (a log line "headroom: ..." and, for nnh, a record). @return false if one runs, in Release, or the
/// desc is out of range (asserts in Debug/Development).
bool headroom_start(const HeadroomDesc& desc = {});
void headroom_cancel();
HeadroomResult headroom_result();   ///< the running or last probe
/// "headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 9 windows, 640 frames)" (+ " measured only" / "inconclusive" /
/// "none: the frame loses slots without load"). @return its length.
int format(char* out, std::size_t size, const HeadroomResult& result);

/// Spends about `time` of CPU now, by the clock (FR-7). Debug/Development; Release: nothing. ≤ 100 ms (asserts).
void busy(Duration time);

// ---- Where the frame went (FR-8, FR-9) ----

struct FrameParts {
    Duration game{};      ///< from the load's end to the next frame() call: update, draw, event dispatch
    Duration submit{};    ///< frame(): the 2D/3D submission, debug pass, end_frame
    Duration engine{};    ///< poll, input, remote, overlay, before the wait
    Duration gpu_wait{};  ///< of the wait, the GPU still drawing (0 when !gpu_measured)
    Duration idle{};      ///< of the wait, idle until the refresh (0 when !gpu_measured)
    Duration wait{};      ///< the whole wait (gpu_wait + idle when measured)
    Duration load{};      ///< a probe's busy load
    Duration gpu{};       ///< the GPU's busy time for the frame (0 when !gpu_measured)
    bool gpu_measured = false;
    Duration total() const; ///< game + submit + engine + wait + load = the frame interval
};

/// The previous frame's parts (Debug/Development; Release: zeros).
FrameParts frame_parts();
/// Whether this system reports the GPU's time (FR-8): the 3DS (Q1, spike pending), not the simulator.
bool can_measure_gpu();

/// The previous frame's scope called `name` (compared as text; FR-9). Engine scope names are listed in
/// docs/api/profile.md and are not stable. @return false when no such scope ran.
bool scope(const char* name, ScopeStats& out);

// ---- operator new (FR-12) ----

/// Whether new calls are counted: nnh_add_game(... COUNT_NEW), or the game's own operator new calls note_new().
bool counting_new();
std::uint32_t new_calls_last_frame(); ///< Release: 0
std::uint64_t new_calls();            ///< since init(); a "mark" is a value read earlier. Release: 0
/// For a game that replaces operator new itself: call it there (cheap, any thread-safe-enough increment).
void note_new();

} // namespace nnh::profile
```

In Release, every function above but `FrameMeter`'s arithmetic (`add`, counts, `verdict`, `passed`, `format`,
`start`/`stop`/`reset`/`skip`) and `frames_judged()` is an inline that does nothing and answers zero, as `<nnh/live.hpp>`
does (`if constexpr` on the flavour). `FrameMeter::verdict()` in Release: judged on the console (`frames_judged()`).

`<nnh/memory.hpp>` gains (experimental):

```cpp
namespace nnh::mem {
/// Bytes the platform itself holds in `region` outside alloc() (FR-13): render targets on the 3DS (and the simulator,
/// which reports the 3DS's numbers). Included in region_stats(); tag_stats(engine_targets_tag()) reads them.
std::size_t region_reserved(MemRegion region);
const MemTag& engine_targets_tag(); ///< the tag "targets"
}
```

`nnh_add_game()` gains the keyword `COUNT_NEW` (cmake/nnh_add_game: links `nnh::count_new` in Debug/Development).

### Platform contract

- `nnh/platform/video.hpp`: `bool gpu_frame_time(std::int64_t& ns)` — the GPU's busy time for the frame submitted by the
  last `end_frame()`, readable after the next `begin_frame()`; false = unknown. 3DS: `C3D_GetDrawingTime()` (ms, float)
  × 1e6; PC false; fake: settable (`fake::set_gpu_frame_time(ns | -1)`).
- `nnh/platform/system.hpp`: `bool frame_times_judged()` — the system's speed is the console's. 3DS true, PC false,
  fake settable (default false, the "simulator" of AC-1). Core ANDs it with the flavour (not Debug) for
  `frames_judged()`.
- `nnh/platform/memory.hpp`: `std::size_t region_reserved(MemRegion)` — bytes held outside `region_alloc()`. 3DS: the
  two screen targets (`C2D_CreateScreenTarget`: 240 × 400 and 240 × 320, RGBA8 + the depth format citro2d asks for)
  plus, with 3D on, the two 3D targets (RGBA8 + DEPTH24_STENCIL8), computed from the sizes and formats the backend
  passes (one function `ctr::target_bytes(w, h, color, depth)`); the PC the same numbers for its simulated targets;
  fake settable.

### Remote and `nnh` (FR-6)

Additive in D28's version 1 (`remote/probe_wire.hpp`, pure, shared with `nnh`):

- Message **Probe (18)**, bytes 8–15: op u8 (1 Start, 2 Cancel), flags u8 (bit 0 strict), window u16, grid u16 (in
  10 µs), confirmations u8, settle u8. Out of range: `Reject::Range`. A Start while a probe runs: refused with a
  ProbeResult whose state is Running.
- Record **ProbeResult (16)**, 24 bytes: seq u16, state u8, flags u8 (bit 0 measured only, bit 1 losing), headroom u32
  (µs), grid u32 (µs), confirmations u16, windows u16, frames u32, frame u32 (the game frame it ended). Sent only after
  a Probe message in this attachment.
- `.nnhs`: `headroom [window N] [grid MS] [strict] [expect >= MS] [within N]` (default within 3600 frames). The runner
  sends Probe, waits for the record, prints the result line, and checks `expect`: a measured-only result passes and
  says so; a judged (or strict) result fails the script (exit 1) when below. Inconclusive fails an `expect`; without
  `expect` it is a warning line.
- Typed command in interactive `nnh run`: `headroom [window N] [strict]` prints the same line.

### Files

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `engine/core/include/nnh/profile.hpp` | changed | the experimental section above, Release inlines |
| `engine/core/include/nnh/memory.hpp` | changed | `region_reserved`, `engine_targets_tag` |
| `engine/core/src/measure/slot_rule.hpp/.cpp` | new | pure: interval → slots, late, stall; verdict from counts, judged, strict |
| `engine/core/src/measure/frame_meter.cpp` | new | `FrameMeter` (add/start/stop/skip/verdict), linked when called |
| `engine/core/src/measure/meter_line.cpp` | new | `FrameMeter::format`, the headroom line |
| `engine/core/src/measure/frame_stamps.hpp/.cpp` | new | the four stamps per frame and per paused tick, `last_frame_interval`, `frames_judged` |
| `engine/core/src/measure/frame_parts.hpp/.cpp` | new | pure split of the stamps and the GPU time into parts; `frame_parts`, `can_measure_gpu` |
| `engine/core/src/measure/headroom_search.hpp/.cpp` | new | pure: the search and confirmations, state, result |
| `engine/core/src/measure/headroom_run.cpp` | new | the engine side: start/cancel, the load at the present point, the internal meter per window, the log line, the record hook |
| `engine/core/src/measure/busy.cpp` | new | `busy()`: spin on `platform::ticks_ns()` |
| `engine/core/src/measure/new_count.cpp` | new | `note_new`, per-frame snapshot, `counting_new` |
| `engine/core/src/measure/count_new_hook.cpp` | new | the opt-in global `operator new`/`delete` replacement (library `nnh_count_new`) |
| `engine/core/src/measure/frame_page.cpp` | new | the overlay's Frame page (FR-11) |
| `engine/core/src/debug/profiler.cpp` | changed | `profile::scope(name, out)` (text compare over the previous table) |
| `engine/core/src/debug/overlay_pages.*` | changed | the Frame page in the SELECT + R cycle (Stats → Frame → Tunables → Watches) |
| `engine/core/src/app/app.cpp`, `app/dev_pause.cpp` | changed | the stamps ①–④ and the load point (Debug/Development only) |
| `engine/core/src/memory/memory.cpp` | changed | reserved bytes in `region_stats`, the `targets` tag |
| `engine/core/src/remote/probe_wire.hpp/.cpp`, `remote_probe.cpp`, `remote_wire.*` | new/changed | message 18, record 16, the session's handling |
| `engine/core/contract/nnh/platform/{video,system,memory}.hpp` | changed | the three queries |
| `engine/platforms/3ds/src/{gpu_time_3ds,memory_reserved_3ds}.cpp`, `system_3ds.cpp` | new/changed | citro3d's drawing time, target bytes, judged = true |
| `engine/platforms/pc/src/…` | new/changed | unknown GPU, judged = false, the 3DS's target bytes |
| `engine/platforms/fake/…`, `platform_fake.hpp` | changed | settable GPU time, judged, reserved bytes; a clock step per `ticks_ns()` read (for `busy`) |
| `cmake/nnh_add_game.cmake`, `engine/core/CMakeLists.txt` | changed | `COUNT_NEW`, the `nnh_count_new` library |
| `tests/framework/alloc_counter.cpp` | changed | also calls `nnh::profile::note_new()` |
| `tools/nnh/src/remote/script_probe.cpp`, `script_runner_probe.cpp`, `script.hpp`, `script_parser.cpp`, `script_interactive.cpp` | new/changed | the `headroom` line and typed command |
| `tools/assetc/src/mesh_report.hpp/.cpp`, `convert_mesh.cpp`, `cmake/nnh_assets.cmake` | new/changed | `--report FILE`, the build passes `nnh_meshes/<name>.txt` |
| `examples/platformer/…` | changed | `frame_meter.*` removed; door, replay and gate runs use `profile::FrameMeter`; scripts' lines |
| `examples/models/…` (`probe.cpp`, modes `probe`, `parts`), `tests/probe.nnhs`, `parts.nnhs`, `vram.nnhs` | new/changed | AC-4, AC-5, AC-8 |
| `examples/foundation/…`, `tests/news.nnhs` | changed | `FOUNDATION_DEMO=news` with `COUNT_NEW` (AC-7) |
| `tests/measure/…`, `tests/remote/test_probe_wire.cpp`, `tools/nnh/tests/…`, `tools/assetc/tests/test_mesh_report.cpp`, `tests/gfx3d/test_submeshes.cpp` | new | the tests below |

### Data and memory

- `FrameMeter`: counts (8 ints + 2 `Duration`) + settings + state ≈ 56 bytes, the game's.
- Stamps and parts: 6 × `int64` + the previous frame's `FrameParts` ≈ 120 bytes, static, Debug/Development.
- Probe: desc + search state + an internal meter + result ≈ 200 bytes, static.
- Frame page: lost slots and stalls since opened, `new` per frame: 16 bytes.
- `new` count: 2 counters (u64 total, u64 at the last frame start).
- No allocation anywhere; nothing at all in Release beyond the meter's arithmetic when a game calls it.
- Time: four `ticks_ns()` reads per frame (≈ 1 µs each on the 3DS, measured in part A's console run), the meter's
  `update()` a few dozen instructions, the page only when shown.

### The probe's search (pure, `headroom_search`)

Steps of the grid `k = 0 .. K` (`K = max / grid`). Trial = `settle` frames skipped, then `window` frames measured
with load `k × grid`; a trial *holds* when no slot was lost.

1. Baseline: `k = 0`. Fails → Done, `losing`, headroom 0 (after one retry: a fail twice).
2. Binary search on `(lo = 0 holds, hi = K + 1 fails)` while `hi − lo > 1`: `mid` holds → `lo = mid`, else `hi = mid`.
3. Confirm `lo` `confirmations` times; a failure steps `lo` down by one and restarts the confirmations.
4. More than 2 step-downs, or a busy load that overshoots its ask by more than one grid step (the clock is the limit) →
   **Inconclusive**.

With the defaults (K = 64): 1 + 7 + 2 windows of 70 frames ≈ 700 frames ≈ 12 s (AC-4: under 30 s).

### Platform work

- **pc:** `gpu_frame_time` false; `frame_times_judged` false; `region_reserved(Vram)` the 3DS's target bytes for the
  targets it simulates (2D always, the 3D pair when 3D is on); `count_new` library builds for MinGW/GCC.
- **3ds:** `gpu_frame_time` from `C3D_GetDrawingTime()` (read after `begin_frame`, for the frame submitted before);
  `frame_times_judged` true; `region_reserved(Vram)` from `ctr::target_bytes` at each target creation and destruction;
  `count_new` for devkitARM (newlib `malloc`). Console checks: AC-2, AC-4, AC-5 (Q1 spike), AC-7, AC-8, AC-10.
- **fake (tests):** settable GPU time, judged, reserved bytes; `set_time_step_per_read(ns)` so `busy()` ends on a manual
  clock; the existing `begin_frame`/`end_frame` calls give the stamps.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1 | `tests/measure/test_slot_rule.cpp` (16.7 → 1 slot, 34 → 2, 17.5 late, 100 → stall, rounding edges), `test_frame_meter.cpp` (600 × 16.7 pass, skip, start/stop/reset, worst/avg) — AC-1 |
| FR-2 | `test_frame_meter.cpp` (`verdict` judged/measured only/strict on the fake's "simulator"; the line ≤ `kMeterLineChars` and its words), `test_frame_stamps.cpp` (`frames_judged` = system ∧ not Debug) — AC-1 |
| FR-3 | `tests/platformer/test_gate_run.cpp`, the door and replay runs through the meter; `level.nnhs`, `doors.nnhs`, `gate.nnhs` in the simulator (PASS (measured only)) and on the console (PASS, 2026-12-08) — AC-2 |
| FR-4 | `tests/measure/test_headroom_search.cpp` (a simulated frame: fixed cost + load → found within one step; confirmations; step-downs; inconclusive with a drifting clock; losing baseline) — AC-3 |
| FR-5 | `tests/measure/test_headroom_run.cpp` on the fake platform: the load sits after the present point in game frames and paused ticks; a probe started while paused completes on paused ticks — AC-3; console `examples/models/tests/probe.nnhs` (held frame, part `set` off) — AC-4 |
| FR-6 | `tests/remote/test_probe_wire.cpp` (round trips, ranges, record lengths), `tools/nnh/tests/test_script_probe.cpp` (parse; expect ≥ 2.0 fails on a strict 1.5, ≥ 1.0 passes; measured only passes), `test_remote_probe.cpp` (a Probe message starts a probe and sends the record); `probe.nnhs` in the simulator — AC-3 |
| FR-7 | `tests/measure/test_busy.cpp` (500 µs on the stepping fake clock within one step) — AC-3 |
| FR-8 | `tests/measure/test_frame_parts.cpp` (pure split; parts add up to the interval; GPU unknown → gpu_wait = idle = 0, `can_measure_gpu` false) and on the fake platform's frames — AC-5; console `parts.nnhs` (Q1 spike) |
| FR-9 | `tests/debug/test_profile_scope.cpp` (a named engine scope found; unknown → false) — AC-5 |
| FR-10 | `tests/gfx3d/test_submeshes.cpp` (a mesh of four submeshes: draws 1, submissions 4) — AC-6 |
| FR-11 | `tests/debug/test_frame_page.cpp` (cycle order, lost slots since opened), screenshot `LIVE_SHOT=frame` or `MODELS_SHOT=frame` in the simulator; console screenshot taken by `parts.nnhs` (2026-12-09) — AC-10 |
| FR-12 | `tests/measure/test_new_count.cpp` (in `nnh_tests`, fed by the framework's counter: 1 per frame, 600 over 600), `examples/foundation` `news.nnhs` with `COUNT_NEW` (simulator; console PASS, 2026-12-08: 1 per frame, 600 over 600); a consumer-style ctest game with its own `operator new` calling `note_new()` links and runs — AC-7 |
| FR-13 | `tests/memory/test_region_reserved.cpp` (fake reserved bytes in `region_stats`, tag `targets`, the sum per tag = the total); `examples/models` `vram.nnhs` logs it on the console (PASS, 2026-12-09: targets 1996800, total 1996800, other 0) — AC-8 |
| FR-14 | `tools/assetc/tests/test_mesh_report.cpp` (the report's numbers = the converted mesh's triangle, vertex, submesh counts as the engine's reader reads them; the shared-vertex fixture `tests/data/gltf/shared_submeshes.gltf` reports both counts) — AC-9 |
| FR-15, FR-16 | part B: the console session, `docs/api/gfx3d.md`, `gfx.md`, `text.md` "Costs" with bench cases and dates — AC-11 |
| FR-17 | the `pc-release` and `3ds-release` builds of an example that calls everything (`examples/foundation` news mode builds in Release), `scripts/check_release_strings.sh` (none of the spec's strings), `examples/hello`'s Release `.text` size unchanged — AC-12 |

## Risks and alternatives

- **citro3d's drawing time** may measure from the submission to the GPU's interrupt, latency included (Q1). The
  spike compares a fill-heavy and a draw-heavy case; the fallback is one line (`gpu_frame_time` false) and the wait
  stays one part.
- **Moving the meter's interval to the present point** changes the numbers the platformer prints (they were frame
  start deltas). The rule's rounding keeps PASS/FAIL; AC-2's console run confirms it.
- **The busy load spins on the clock**: on the 3DS `svcGetSystemTick` is a cheap SVC; the load's overshoot is checked by
  the search (inconclusive). Alternative (a calibrated loop count) rejected: it needs calibration per CPU speed
  (New 3DS) and drifts with caches.
- **`COUNT_NEW` and a game's own `operator new`**: documented as either/or; a game that asks for both gets a duplicate
  symbol at link time (a clear error), never two counters.
- **Stamps cost**: four clock reads a frame in Debug/Development; measured and stated; zero in Release (AC-12).
- **The platformer gate's search** uses `slots_lost` (a measurement) to search limits even where the verdict is
  measured only; only its final PASS/FAIL line follows the verdict.
- **Too large for one night**: the stage order puts the meter, the probe and the parts first; the Frame page, VRAM
  and the model report are last and can slip to a later night without blocking the rest.

## Stage 0 results (2026-12-08)

- `ctest` of `pc-debug` green at the branch's start (spec 039's final pass); the 3DS `hello` (3ds-release) `.text`
  202 540 bytes, `data` 29 784, `bss` 106 360; the PC `hello` (pc-release) `.text` 140 460 (AC-12's reference).
- The platformer's scripts in `pc-dev` with the simulator's software renderer, before this spec: `level.nnhs` PASS
  (`replay: done 900 frames sum E445E8B2: 60 Hz PASS (level1 worst 17.6 ms, missed 0/599; bonus worst 17.0 ms, missed
  0/299)`), `doors.nnhs` PASS (`doors: done 10 irises frames 891 worst 17.1 ms avg 16.7 ms: 60 Hz PASS`), `gate.nnhs`
  **FAIL** (`bench: FAIL 4 layers + 300 sprites, avg 36.3 ms, worst 74.6 ms, missed 600 of 600 frames`: the software
  renderer is far slower than the console; the gate's 3ds-dev PASS on the console is AC-2's reference).

## Stage 2 results

- With the engine's meter (`pc-dev`, software renderer): `level.nnhs` PASS (`replay: done 900 frames sum E445E8B2: 60 Hz PASS
  (measured only)`, each level's meter line before it), `doors.nnhs` PASS (`doors: done 10 irises: 890 frames, 0 slots lost,
  1 late, ...: 60 Hz PASS (measured only)`), `gate.nnhs` PASS as measured only (`bench: PASS (measured only) 4 layers + 300
  sprites, avg 35.9 ms, worst 66.3 ms, lost 677 slots in 600 frames`). The replay sum `E445E8B2` is unchanged.
- Refinements: `kMeterLineChars` is 128 (the door run's label and a measured-only line need 121); a frame of 0 or less is not
  a frame (`add()`), so a Release build's `update()` counts nothing; `FrameMeter` has a non-explicit default constructor
  (arrays of meters); the gate's trial lines say `lost N slots in M frames` (a stall loses several).

## Stages 3–6 refinements

- `profile::scope(name)` adds up every scope of that text (the engine records `transition` from two places).
- The probe's search state lives in `headroom_search.*` (pure), its engine side in `headroom_run.cpp`, reached through a
  present hook (`g_present_hook`, null unless a probe runs), so a game that never probes links none of it. An
  out-of-range `HeadroomDesc` is refused with a log line rather than an assert (the remote checks the same ranges).
  `busy()` gives up after a million equal clock reads (a test's stopped clock never hangs).
- The probe's line (`format(HeadroomResult)`) is its own pure file, `headroom_line.cpp`, compiled into `nnh` too: the
  script runner prints the console's text. A ProbeResult's `frame` is the frame starting when it was sent; after a
  `headroom` line the script's clock goes on at that frame + 1, or at it while the script has the game paused.
- Measuring one part of a *held* frame needs `step 1` after the `set`: the held frame is a replay of recorded draws.
- `examples/models`' probe page registers its live values in its constructor (a script resolves names when it sends
  them) and lives in `frame_probe_scene.*` (LEFT; `MODELS_DEMO=probe`); it also logs `vram:` (T6.3 in this page, not the
  check mode) and the clock read's cost (T7.2). `examples/foundation` holds the instruments (`news.*`).
- The overlay's live pages keep their numbers (1 Tunables, 2 Watches); the Frame page is 3, second in the cycle. Its
  meter skips the first draw after opening (it reads the frame before).
- `nnh::count_new` is an object library, linked by `COUNT_NEW` only in Debug and Development; the test framework's counter
  feeds the count through `alloc_counter::on_new()` (the tool tests link the framework without the engine).
- The model report is `nnh_meshes/<name>.nnhmesh.txt` (beside `<name>.nnhmesh.d`); "in the file" counts each POSITION
  accessor the placed primitives use once.

## Stage 7 results (2026-12-08)

- `ctest` pc-release: 367 of 367 (consumer-full included). pc-debug: see the final pass below.
- 3ds-release and 3ds-dev build without a warning (a `-Wformat-truncation` warning in the line helpers fixed).
- `hello` Release: 3DS `.text` 202 556 bytes (stage 0: 202 540; +16: `region_stats()` asks the platform for the targets'
  bytes, FR-13's own cost). PC: the spec's symbols in `hello.exe` are about 300 bytes (`region_reserved`,
  `engine_targets_tag`, the three platform queries); the stage 0 figure of the PC binary was from an older build and is
  not comparable.
- `scripts/check_release_strings.sh` (with spec 038's strings): the `.3dsx` of hello, foundation and models and the
  `.exe` of the same pass. The 3DS `hello.elf` lists `dev_pause.hpp` in its DWARF line tables (no symbol): the `.elf`
  keeps DWARF, so check the `.3dsx`, as the script's comment says for live values.
- Measured in the simulator (pc-debug, software renderer): a clock read about 112 ns (four per frame: 0.45 µs); the
  console's number is stage 8's (`parts.nnhs`).
- Found, not fixed (not this spec's): after a script fails with messages already sent for later frames, `nnh`'s Bye
  (frame 0 = "now") is refused as out of order, so the game never quits and `nnh` waits until stopped.

## Constitution Check (after design)

Unchanged from before the design. The three contract queries each have an "unknown" answer, so no system needs
`#ifdef` and the fake platform drives every branch (I). Everything this spec measures is compiled out of Release
except the meter's arithmetic, which a game must call to link (V, X, XI). The additions are experimental parts of
two stable headers and one new message and record in D28's version 1, sent only after the PC asks (XII).
