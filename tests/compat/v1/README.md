# The frozen 1.x compatibility check

Spec: [034](../../../specs/034-versions-and-releases/spec.md) (FR-12, AC-4) · The promise:
[stability.md](../../../docs/api/stability.md)

These sources call the main entry points of every **stable** public header the way a game does, written against the
API pages. They are compiled, never linked or run: the OBJECT library `nnh_compat_v1` is built with the examples
(`NNH_BUILD_EXAMPLES`), so every repository preset, PC and 3DS, compiles it; `v1_3ds.cpp` only in 3DS presets. The
`nnh_add_game()` keywords are checked by the consumer project's call ([tests/consumer/game](../../consumer/game/CMakeLists.txt)).

**Frozen at `v1.0.0`.** Every later 1.x must build these files unchanged; deprecation warnings are allowed, any error
breaks the promise. Change a file here only in a major release. Adding a file for a new stable header is allowed (it
doesn't weaken the check); editing or removing a line is not. Experimental parts (3D drawing, live values, the
hot-reload queries) are left out on purpose.

| File | Headers |
|------|---------|
| `v1_core.cpp` | app, build, version, log, assert, result, memory, fs (+ `nnh::save`), system, time, profile, events, scene, debug, the umbrella `nnh.hpp` |
| `v1_input.cpp` | input, actions |
| `v1_draw.cpp` | gfx, texture, font (text through gfx) |
| `v1_audio.cpp` | audio (sounds, voices, groups, music) |
| `v1_data.cpp` | assets (stable part), data, saves |
| `v1_world.cpp` | collision, tilemap, pathfinding |
| `v1_entities.cpp` | pool, entities, prefabs, hierarchy, transform |
| `v1_motion.cpp` | ease, tween, animation, particles, camera, transition |
| `v1_ui.cpp` | ui, localization |
| `v1_math.cpp` | math, math3d |
| `v1_3ds.cpp` | `<nnh/3ds/console.hpp>`, `launch.hpp`, `network.hpp` (3DS presets) |
