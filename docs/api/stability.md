# Stability: what 1.x promises

Spec: [034](../../specs/034-versions-and-releases/spec.md) · Decision: [D57](../architecture/decisions.md) ·
Constitution: [article XII](../process/constitution.md#xii-keep-the-promise) · Version: [version.md](version.md) ·
Changes: [CHANGELOG.md](../../CHANGELOG.md)

NNHGE follows [Semantic Versioning 2.0.0](https://semver.org/) applied to the **stable surface** below. From `v1.0.0`
until `v2.0.0`, a game that builds and runs with 1.x builds and runs the same with any later 1.y after recompiling.
Games are always recompiled: there is no binary (ABI) promise.

## The version rules

| Release | May contain |
|---------|-------------|
| PATCH (`1.0.1`) | bug fixes, performance, docs; no new or changed public API |
| MINOR (`1.1.0`) | additions to the stable surface, deprecations, any change to experimental parts, new `nnh` commands or options, new `nnh_add_game()` keywords, new `.nnhs` commands |
| MAJOR (`2.0.0`) | anything that breaks the promise below |

Pre-releases (`1.0.0-rc.1`, `-rc.2`, …) are outside the promise between each other. Between releases `main` carries the
next version with the label `dev` (`1.1.0-dev`), which never names a release. Only the latest minor gets patch releases
(no long-term support branches); security fixes are released the same way.

## Stable in 1.x

1. The game-facing public headers `<nnh/*.hpp>` (not `nnh/detail/`): their documented names, signatures and behaviour,
   except the parts marked experimental; the 3DS extension headers `<nnh/3ds/*.hpp>`.
2. `nnh_add_game()` and its keywords, the `nnh::engine` target, the `NNHGE_VERSION*` variables, the engine options a game
   may set (`NNH_BUILD_*`, `NNH_CCACHE`), and the six preset names (`pc-debug`, `pc-dev`, `pc-release`, `3ds-debug`,
   `3ds-dev`, `3ds-release`).
3. The **source input formats** the build accepts: images, sounds, the Tiled `.tmj` subset, Aseprite JSON exports, the
   glTF subset, fonts, and the data-asset and string-file TOML subsets. A source file a 1.x build accepts is accepted by
   every later 1.y with the same meaning.
4. The **save formats** written on players' devices: spec 002's container, spec 027's save format and spec 017's
   bindings overrides. See [Saves outlive 1.x](#saves-outlive-1x).
5. The `nnh` commands, their options and exit codes, the `nnh.toml` keys, and the `.nnhs` script language: a script
   valid in 1.x is valid and means the same in every later 1.y. The commands' output text is not stable, except lines a
   page documents as stable.

### What a minor release may still do to stable parts

- add headers, functions, and overloads that don't make an existing call ambiguous;
- add members at the end of `*Desc` and options structs, with default values;
- add enumerators (write `switch` statements over engine enums with a `default`);
- add events, `nnh_add_game()` keywords, engine options, `nnh` commands and options, `.nnhs` commands and optional
  `nnh.toml` keys;
- deprecate (below).

### Game code the promise does not cover

Like [Abseil's guidelines](https://abseil.io/about/compatibility): code in `nnh::detail`; forward declarations of engine
types; taking the address of engine functions; `sizeof`, alignment or layout of engine types; specialising engine
templates; relying on undocumented behaviour; log and message text; self-check goldens, exact pixels and timings across
versions.

## Not stable

May change in any release, for the reason given:

- everything under `nnh/detail/`: engine internals the public headers need;
- the platform contract (`nnh/platform/*`) and the platform libraries: how a new system plugs in, not a game API;
- converted formats (`.nnhmap`, `.nnhmesh`, `.nnhsprite`, NNHD, font and string outputs): every build regenerates them;
- the game↔tool wire protocol: a game and the `nnh` of the same release always match (`nnh` explains a mismatch);
- environment variables used for testing and screenshots (`NNH_EXIT_AFTER_FRAMES`, `NNH_SCREENSHOT`, …);
- log and message text, except lines a page documents as stable;
- exact self-check goldens, pixels and timings across versions;
- sizes of engine types, and binary compatibility.

## Experimental in 1.x

Parts no real game used before 1.0. An experimental part says so in its header comment and at the top of its API page
(`Experimental in 1.x`); it may change in a minor release, and every such change is listed under `### Experimental` in
the changelog's notes for that release. It becomes stable in a minor release, by a changelog entry and an edit of this
page, never silently. Today: 3D (`<nnh/mesh.hpp>`, `<nnh/gfx3d.hpp>`), live values (`<nnh/live.hpp>`), the hot-reload
queries of `<nnh/assets.hpp>`, spec 035's mixer additions to `<nnh/audio.hpp>` (ducks, fades, the channel, music from
memory, sound facts, the Interface group; `music::Options::preload`, `music::stream_stats()`) and the deterministic game-logic kit (`<nnh/random.hpp>`, `<nnh/checksum.hpp>`,
`<nnh/smooth.hpp>`, `<nnh/step_clock.hpp>`, `<nnh/logic3d.hpp>`, `<nnh/floats.hpp>`) and dialogue
(`<nnh/dialogue.hpp>`: the line queue, the cinematic mode and the ready subtitle; spec 036's text additions to
`<nnh/gfx.hpp>` and `<nnh/ui.hpp>` are stable) and 2D at a stereo depth (`<nnh/stereo.hpp>`, spec 041; its
`screenshot NAME anaglyph` script option and `nnh run --eye` are stable from their release) and cheap static 2D
(`<nnh/text_cache.hpp>`, `<nnh/texture_pixels.hpp>`, spec 039; its `expect-same-picture` script line is stable from its
release) and 3D motion and collision (`<nnh/curve.hpp>`, `<nnh/collision3d.hpp>`, spec 042; its `Vec3`/`Quat` tween
kinds in `<nnh/tween.hpp>` and its `Vec3` fields and `MeshRef` in `<nnh/data.hpp>` are experimental C++, while their
written forms in data files, `at = [x, y, z]` and `model = "models/drone"`, are source input and stable from their
release).

## Deprecation

A stable item is removed only in a major release, and only after at least one minor release in which it was deprecated.

- C++: `NNH_DEPRECATED("use X; removed in 2.0")` on the function, type, enumerator or variable
  ([version.md](version.md#deprecating-an-api)). Every use warns with the message; silence it with the compiler's own
  flag (`-Wno-deprecated-declarations`), there is no engine switch.
- `nnh_add_game()` keywords: a deprecated keyword prints a CMake deprecation warning naming its replacement and still
  works (`cmake/nnh_deprecations.cmake`). Engine options likewise.
- `nnh` options and `.nnhs` commands: a deprecated one prints a one-line warning and still works. (Nothing is deprecated
  in 1.0; the warning code arrives with the first one.)
- Every deprecation is listed under `### Deprecated` in the [changelog](../../CHANGELOG.md).

A compile-only check frozen at `v1.0.0` ([tests/compat/v1](../../tests/compat/v1/README.md)) uses the main entry points
of every stable header and every `nnh_add_game()` keyword (the consumer project's call); every 1.x must build it
unchanged (deprecation warnings allowed), on the PC and in a 3DS preset.

## Saves outlive 1.x

A save file written by any release is read by every later release, 2.x included: spec 002's container, spec 027's
encoding and spec 017's bindings overrides. Spec 027 migrates the game's own fields; this promise covers the engine's
part. A player's progress is the one thing an update must never lose.

## Every public header

Checked by `python -I scripts/docs_tool.py check` (`scripts/docs_stability.py`): every public header appears in exactly
one row; a header missing here, a row naming a header that doesn't exist, or an experimental header or page without the
marker fails the check.

| Header | Class | Page | Notes |
|--------|-------|------|-------|
| `<nnh/actions.hpp>` | stable | [actions.md](actions.md) |  |
| `<nnh/animation.hpp>` | stable | [animation.md](animation.md) |  |
| `<nnh/app.hpp>` | stable | [app.md](app.md) |  |
| `<nnh/assert.hpp>` | stable | [assert.md](assert.md) |  |
| `<nnh/assets.hpp>` | stable with experimental parts | [assets.md](assets.md) | the hot-reload queries `reload_count()`, `reloaded()`, `reloaded_paths()` and `AssetsReloaded` are experimental (spec 031); the rest is stable |
| `<nnh/audio.hpp>` | stable with experimental parts | [audio.md](audio.md) | spec 035's additions are experimental: `AudioGroup::Interface` (and `kAudioGroupCount` 4), `Duck`, `duck`/`release_duck`/`duck_level`/`duck_while`/`stop_ducking`, `fade`/`fade_out`/`position`, `SoundChannel`, `music::play`/`crossfade` with a `Sound`, `music::Options::preload` and `music::stream_stats`/`reset_stream_stats`/`StreamStats`/`kNoStreamQueued` (D74), `sound_info`/`SoundInfo`/`kMaxSoundBytes`/`kMaxDuckRules`; the rest is stable |
| `<nnh/build.hpp>` | stable | [build.md](build.md) |  |
| `<nnh/camera.hpp>` | stable | [camera.md](camera.md) |  |
| `<nnh/checksum.hpp>` | experimental | [checksum.md](checksum.md) | the deterministic game-logic kit (spec 037): no game has used the public form before 1.0 |
| `<nnh/collision.hpp>` | stable | [collision.md](collision.md) |  |
| `<nnh/collision3d.hpp>` | experimental | [collision3d.md](collision3d.md) | 3D shape tests (spec 042): no game has used the public form before 1.0; `Sphere` and `Aabb3` moved here from `<nnh/mesh.hpp>` |
| `<nnh/curve.hpp>` | experimental | [curve.md](curve.md) | 3D curves and `CurveCursor` (spec 042): no game has used the public form before 1.0 |
| `<nnh/data.hpp>` | stable with experimental parts | [data.md](data.md) | spec 042's additions are experimental: `nnh::Vec3` members and `data::MeshRef` with `path(MeshRef)`; their written forms (`[x, y, z]`, a model path) are stable source input; the rest is stable |
| `<nnh/debug.hpp>` | stable | [debug.md](debug.md) |  |
| `<nnh/dialogue.hpp>` | experimental | [dialogue.md](dialogue.md) | spec 036: the line queue, the cinematic mode and the ready subtitle; no second game has used them yet |
| `<nnh/ease.hpp>` | stable | [tween.md](tween.md) |  |
| `<nnh/entities.hpp>` | stable | [entities.md](entities.md) |  |
| `<nnh/events.hpp>` | stable | [events.md](events.md) |  |
| `<nnh/floats.hpp>` | experimental | [floats.md](floats.md) | the float mode's scope and the subnormal watch (spec 037) |
| `<nnh/font.hpp>` | stable | [fonts.md](fonts.md) |  |
| `<nnh/fs.hpp>` | stable | [fs.md](fs.md) |  |
| `<nnh/gfx.hpp>` | stable | [gfx.md](gfx.md) | spec 036's `TextOptions::first_line`/`line_count`/`max_chars`, `TextLine` and `measure_lines` were born stable |
| `<nnh/gfx3d.hpp>` | experimental | [gfx3d.md](gfx3d.md) | 3D (spec 026; presentation options, fog and saturation, spec 040; the numbers of stereo, comfort limits, `set_layer_depth` and the readout, spec 041): no game has used it before 1.0 |
| `<nnh/hierarchy.hpp>` | stable | [hierarchy.md](hierarchy.md) |  |
| `<nnh/input.hpp>` | stable | [input.md](input.md) |  |
| `<nnh/live.hpp>` | experimental | [live.md](live.md) | Development tooling (spec 030), young; nothing in a shipped game depends on it |
| `<nnh/localization.hpp>` | stable | [localization.md](localization.md) |  |
| `<nnh/log.hpp>` | stable | [log.md](log.md) |  |
| `<nnh/logic3d.hpp>` | experimental | [logic3d.md](logic3d.md) | the 3D forms of the kit (spec 037) |
| `<nnh/math.hpp>` | stable | [math.md](math.md) |  |
| `<nnh/math3d.hpp>` | stable | [math3d.md](math3d.md) | plain value types with the same bits everywhere |
| `<nnh/memory.hpp>` | stable with experimental parts | [memory.md](memory.md) | `region_reserved()` and `engine_targets_tag()` are experimental (spec 038); the rest is stable |
| `<nnh/mesh.hpp>` | experimental | [mesh.md](mesh.md) | 3D (spec 026; `make_quad`, `AlphaMode::Add`, `Material3D::fog`, spec 040): no game has used it before 1.0 |
| `<nnh/nnh.hpp>` | stable |  | the umbrella header: includes the headers it lists |
| `<nnh/particles.hpp>` | stable | [particles.md](particles.md) |  |
| `<nnh/pathfinding.hpp>` | stable | [pathfinding.md](pathfinding.md) |  |
| `<nnh/pool.hpp>` | stable | [pool.md](pool.md) |  |
| `<nnh/prefabs.hpp>` | stable | [prefabs.md](prefabs.md) |  |
| `<nnh/profile.hpp>` | stable with experimental parts | [profile.md](profile.md) | spec 038's additions are experimental: `FrameMeter`, `MeterCounts`, `MeterSettings`, `Verdict`, `kDisplaySlot`, `kMeterLineChars`, `frames_judged`, `last_frame_interval`, the headroom probe (`HeadroomDesc`, `HeadroomResult`, `HeadroomState`, `headroom_start`/`cancel`/`result`, `format`), `busy`, `FrameParts`, `frame_parts`, `can_measure_gpu`, `scope`, `counting_new`, `new_calls_last_frame`, `new_calls`, `note_new`; the scopes and `slowest` are stable; the engine's scope names are not part of the promise |
| `<nnh/random.hpp>` | experimental | [random.md](random.md) | spec 037; the sequences of `Random` and `hash` are frozen for 1.x by the changelog entry that declares the header stable, not before |
| `<nnh/result.hpp>` | stable | [result.md](result.md) |  |
| `<nnh/saves.hpp>` | stable | [saves.md](saves.md) |  |
| `<nnh/scene.hpp>` | stable | [scene.md](scene.md) |  |
| `<nnh/smooth.hpp>` | experimental | [smooth.md](smooth.md) | spec 037 |
| `<nnh/step_clock.hpp>` | experimental | [step-clock.md](step-clock.md) | spec 037 |
| `<nnh/stereo.hpp>` | experimental | [stereo.md](stereo.md) | 2D at a stereo depth (spec 041, D66): no game has used it yet; `<nnh/gfx.hpp>` is unchanged |
| `<nnh/system.hpp>` | stable | [system.md](system.md) |  |
| `<nnh/text_cache.hpp>` | experimental | [text-cache.md](text-cache.md) | cached text (spec 039, D68): no game has used it yet; `<nnh/gfx.hpp>` is unchanged |
| `<nnh/texture.hpp>` | stable | [texture.md](texture.md) |  |
| `<nnh/texture_pixels.hpp>` | experimental | [texture-pixels.md](texture-pixels.md) | textures made and changed in code (spec 039, D69); `<nnh/texture.hpp>` is unchanged |
| `<nnh/tilemap.hpp>` | stable | [tilemap.md](tilemap.md) |  |
| `<nnh/time.hpp>` | stable | [time.md](time.md) |  |
| `<nnh/transform.hpp>` | stable | [transform.md](transform.md) |  |
| `<nnh/transition.hpp>` | stable | [transition.md](transition.md) |  |
| `<nnh/tween.hpp>` | stable with experimental parts | [tween.md](tween.md) | `nnh::Vec3` and `nnh::Quat` as tween values are experimental (spec 042); the rest is stable |
| `<nnh/ui.hpp>` | stable | [ui.md](ui.md) | spec 036's `Ui::set_reveal_chars` was born stable |
| `<nnh/version.hpp>` | stable | [version.md](version.md) | the version itself and `NNH_DEPRECATED` |
| `<nnh/3ds/console.hpp>` | stable | [3ds-extensions.md](3ds-extensions.md) | 3DS extension header |
| `<nnh/3ds/launch.hpp>` | stable | [3ds-extensions.md](3ds-extensions.md) | 3DS extension header |
| `<nnh/3ds/network.hpp>` | stable | [3ds-extensions.md](3ds-extensions.md) | 3DS extension header |
| `<nnh/platform_fake.hpp>` | not stable | | the fake platform's controls, for the engine's own tests |
| `<nnh/detail/*.hpp>` | not stable | | engine internals the public headers need |
| `<nnh/platform/*.hpp>` | not stable | | the platform contract ([platforms.md](../architecture/platforms.md)) |
