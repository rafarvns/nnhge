# Core and platform libraries

> Status: **implemented** (spec 002 stages 1–8): layout, CMake targets, contract areas (app, video,
> input, time, log, crash, memory, fs, system; later assets (spec 007) and audio (spec 008, decision
> D21: voices, samples and streams; the mixing rules stay in core; assets also open as streams) and remote (spec 013,
> D28: Debug/Development only); video gained `draw_tiles` (spec 012, D26) and `finish_frames` (D47)), the fake platform, conformance tests, capabilities
> ([docs/api/system.md](../api/system.md)) and the first extension header (`<nnh/3ds/console.hpp>`; spec 011 adds `network.hpp` and `launch.hpp`:
> [api/3ds-extensions.md](../api/3ds-extensions.md)).

## The idea

NNHGE is a **portable core** plus **one library per system** that plugs into it.

```
          game
            │  <nnh/...>  (+ optional <nnh/3ds/...> extensions)
        nnh::core ─────────── platform contract (nnh/platform/*.hpp)
            ▲                        ▲ implemented by exactly one of
            │          ┌─────────────┼──────────────┬───────────────┐
            │   nnh::platform_pc  nnh::platform_3ds  nnh::platform_fake  (later: _switch, _wiiu)
            │      SDL3            libctru/citro2d    tests only
```

- **`nnh::core`**: everything portable — loop, events, scenes, logging, memory accounting, file rules,
  math. It never includes a system SDK header.
- **Platform contract**: small headers (`nnh/platform/video.hpp`, `input.hpp`, `time.hpp`, `fs.hpp`,
  `log.hpp`, `crash.hpp`, `system.hpp`, `remote.hpp` (spec 013, Debug/Development only: bytes to and from the PC
  that started the game, and reading the screens back), `float_env.hpp` (spec 037, D59: whether floats too small to be
  normal are treated as zero, as the 3DS does, and the CPU's flags that say it happened; **the one area callable before
  `init()`**: it touches only the calling thread's float control word), ...) declaring the functions a system library
  must provide, each documented with its exact behaviour.
- **`nnh::platform_<system>`**: a static library implementing the whole contract for one system, with its
  own folder, CMake target, README, extension headers and notes.

## How it plugs in: at link time

The preset picks the platform; CMake links `nnh::core` with exactly one platform library. Calls through
the contract are plain function calls — **no virtual dispatch, no runtime registry** (consoles can't load
libraries at runtime, and each build only ever has one platform). This is the Bridge pattern resolved by
the linker ([patterns.md](patterns.md)).

Games link one target, `nnh::engine`, which is `nnh::core` + the selected platform.

D75 (fix branch, console run pending): assets has a read-ahead hint for streamed music — `asset_read_ahead(stream,
memory, bytes, plan)`, `asset_read_ahead_bytes()` (0: core doesn't ask) and `asset_read_ahead_counts()` — that never
changes what `asset_read_at()` returns. The 3DS runs it on **a platform thread**, the engine's first of its own; the
rule for any platform thread: it never calls core (no log, no events, no memory accounting), touches core's memory only
between the hint and the `asset_close()` that stops it, and is joined by the platform's shutdown. The ring it runs is
pure and shared (`engine/platforms/shared/read_ahead_ring.*`); the fake runs it inline, the PC reads synchronously.
Conformance: `an_asset_stream_reads_the_same_bytes_with_read_ahead` (fake and PC).

Spec 039 (D69, implemented): video has `texture_update` (a rectangle of an RGBA or coverage texture made by the
platform, written when the GPU uses no submitted frame: 3DS Morton-order writes in linear memory and a data-cache
flush of the tile rows touched, PC `SDL_UpdateTexture` and the CPU rasteriser's copy, the fake its copies) and
`texture_read_alpha` (coverage read back exactly: the 3DS from its `GPU_LA4` nibbles, the PC from a kept copy), each
in its own file per platform (`texture_update_<system>.cpp`) and declared at the end of `video.hpp`; a game that
never changes a texture or caches a text links neither. Conformance: `test_texture_update_fake.cpp`,
`test_texture_update_pc.cpp`.

Spec 038 (D70, D71, implemented, console checks passed): three queries, each with an "unknown"/0 answer —
`frame_times_judged()` (system.hpp: the 3DS true, the simulator false; core ANDs it with "not a Debug build" for the 60 Hz
verdict), `gpu_frame_time(ns)` (video.hpp, declared last: the 3DS from citro3d's `C3D_GetDrawingTime()`, the PC false) and
`region_reserved(region)` (memory.hpp: the render targets' VRAM, computed from their sizes and formats by
`engine/platforms/shared/target_bytes.hpp`; the PC reports the 3DS's numbers). One file per platform
(`measure_<system>.cpp`); the fake sets each, steps its clock per read (`set_time_step_per_read`) or per `begin_frame()`
(`set_begin_frame_wait`). Conformance: `test_measure_pc.cpp`.

Spec 029 (D49/D50, implemented): video has `texture_create_alpha` (8-bit coverage in multiples of 17, drawn as white
texels of that alpha: 3DS `GPU_LA4`, PC RGBA8 accounted as 1 byte per pixel, the fake a copy) and system has
`system_language()` (a BCP 47-style tag: 3DS CFGU language and region, PC `NNH_SIM_LANGUAGE` or `language.ini`, fake
settable). Each lives in its own source file per platform (`texture_alpha_<system>.cpp`, `language_<system>.cpp`), so
a game that never uses fonts or localization links neither; conformance tests cover both. Their declarations sit at
the end of `video.hpp`/`system.hpp` so the existing ones keep their lines in every game's debug information.

## Contract rules

- **One-way dependency**: platform libraries never call `nnh::core` (not even to log). They report
  problems through return values and `platform::last_error()`; core logs them. Core → contract is the
  only direction, so the libraries link without cycles.

- The contract is the **only** thing core knows about a system. Adding a system = implementing the
  contract in a new library; core does not change.
- Every contract function documents: inputs, outputs, when it's called, what it may not do (e.g. allocate
  per frame), and the behaviour expected on failure.
- **Conformance tests** (`tests/platform_conformance/`) exercise the contract and run against the fake
  and PC platforms in CI; on 3DS they run as a test program on the console.
- A system that can't support a contract feature implements it as a documented no-op and reports the
  missing capability (below).

## System-specific features: capabilities + extensions

1. **Capability queries** in core: `nnh::system::has(Capability::Stereo3D)`, `::TouchScreen`,
   `::SecondScreen`, `::CStick`, ... plus `nnh::system::info()` (name, model, memory).
2. **Portable API when it makes sense**: e.g. 3D depth is a core API; the 3DS uses the stereo screen and
   the slider, the PC simulator shows a slider, systems without it report no capability.
3. **Extension headers** for things that only exist on one system: `<nnh/3ds/...>`, shipped by that
   platform library (e.g. reading the 3DS's step counter or play coins). Including one makes that game
   file non-portable on purpose; the build fails clearly on other platforms. Keep extension use in a
   few files of the game, behind the game's own interface.

## Folder layout

```
engine/core/include/nnh/<module>.hpp           public portable API
engine/core/contract/nnh/platform/<area>.hpp   the platform contract
engine/core/src/<module>/...                   core implementation
engine/platforms/<system>/CMakeLists.txt       nnh::platform_<system>
engine/platforms/<system>/src/<area>_<system>.cpp
engine/platforms/<system>/include/nnh/<system>/...   extension headers (optional)
engine/platforms/<system>/README.md            requirements, limits, capabilities, setup
engine/platforms/shared/                       code reused by several platforms (e.g. stdio_fs.cpp: the fs
                                               contract on C stdio, used by pc and 3ds; float_env_host.cpp: the
                                               host CPU's float mode, used by pc and fake)
```

## Adding a new system (e.g. Switch)

1. Spec for the platform (toolchain, limits, capabilities).
2. `engine/platforms/switch/` implementing every contract header; presets `switch-*`.
3. Conformance tests and every example pass on it; README and `docs/tech/` page written.
4. Capability table in `docs/api/system.md` updated.
