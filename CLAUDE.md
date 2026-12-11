# CLAUDE.md

This file guides Claude Code (claude.ai/code) when working in this repository.

## What this is

**NNHGE — Native Nimble Homebrew Game Engine.** An open-source (zlib) C++ game engine that produces
**native executables for homebrew-enabled Nintendo consoles**. First target: **Nintendo 3DS**. Later
targets (Switch, Wii U, …) must fit the same platform layer without rewriting games.

Three pillars:

1. **Engine** — C++ library with a small, well-documented, powerful public API, **event-driven**
   (event bus + scenes).
2. **PC simulator** — the same game code builds as a native desktop app (SDL3; Windows first) that mimics
   the console (two screens, buttons, 60 Hz, 3DS limits). A host build, not an emulator.
3. **NNH Link** (spec 011, `apps/nnh-link` + `nnh serve`) — a console app that asks the PC to build,
   receives the result, runs it and streams logs back. Compilation always happens on the PC
   ([guide](docs/guides/nnh-link.md)).

Artifacts: 3DS → `.3dsx` (Homebrew Launcher) and `.cia` (HOME Menu, planned).

Status and next steps: [docs/ROADMAP.md](docs/ROADMAP.md). Prior art: [docs/REFERENCES.md](docs/REFERENCES.md).

## Where the rules live

| Topic | Read |
|-------|------|
| Non-negotiable rules (checked in every plan) | [docs/process/constitution.md](docs/process/constitution.md) |
| Architecture: events, scenes, patterns, folders, decisions | [docs/architecture/](docs/architecture/) |
| How we work: SDD, TDD, SOLID | [docs/process/](docs/process/) |
| Technology: devkitPro/3DS, CMake, C++ subset, SDL3 | [docs/tech/](docs/tech/) |
| Public API reference | [docs/api/](docs/api/) |
| Feature specs | [specs/](specs/) |

## How we work

```
spec (approved by the maintainer) → plan (Constitution Check) → tasks → TDD per task → review → docs + example → ROADMAP
```

- **No feature code without an approved spec** in `specs/NNN-slug/`. Bug fixes start with a failing test.
- **Test first** for all logic in `engine/core/src/<module>/`; backends are verified by examples, simulator
  screenshots and the 3DS.
- **Small steps**: one roadmap item at a time, working on PC *and* 3DS, documented, with an example.
- **Organized files**: one concept per file, `.cpp` aim ≤ 200 / hard 400 lines, one public header per
  module, explicit CMake source lists ([project-structure.md](docs/architecture/project-structure.md)).
- **Query for state, events for changes**; scenes for game modes; no platform `#ifdef` in game code or
  public headers; no exceptions/RTTI/per-frame heap in the engine.
- **Docs with every change**: after any modification, run the `nnh-docs` skill — update every doc the
  change made false and check links. Repository docs are the source of truth; the
  [GitHub wiki](https://github.com/rafarvns/nnhge/wiki) is generated from them by CI on push to `main`
  (never edit it by hand). A Stop hook (`.claude/settings.json` → `scripts/hooks/docs_reminder.py`)
  sends you back if a turn ends with changed files but no doc change, or with broken links. See
  [docs/process/documentation.md](docs/process/documentation.md).

Project skills (`.claude/skills/`): `nnh-architecture`, `nnh-spec`, `nnh-tdd`, `nnh-new-module`,
`nnh-review`, `nnh-docs`, `nnh-devkitpro`, `nnh-cmake`, `nnh-cpp`, `nnh-sdl3`.
Project agents (`.claude/agents/`): `nnh-spec-writer` → `nnh-architect` → `nnh-tdd-developer` →
`nnh-reviewer`; specialists `nnh-3ds-specialist`, `nnh-build-engineer`. Mapping per step:
[docs/process/README.md](docs/process/README.md).

## Repository layout

Portable core + one library per system, plugged in at link time through the platform contract
([platforms.md](docs/architecture/platforms.md)). Foundation services (spec 002, implemented):
`<nnh/time.hpp>`, `<nnh/log.hpp>`, `<nnh/assert.hpp>`, `<nnh/result.hpp>`, `<nnh/memory.hpp>`,
`<nnh/fs.hpp>` (+ `nnh::save`), `<nnh/system.hpp>`, `<nnh/profile.hpp>`, debug overlay — use them instead
of ad-hoc code ([foundation.md](docs/architecture/foundation.md), demo `examples/foundation`). Event bus
and scenes (spec 001, implemented; demo `examples/scenes`): `<nnh/events.hpp>` — `subscribe`/`publish`/`Subscription`, delivered in
`nnh::frame()` ([api/events.md](docs/api/events.md)); `<nnh/scene.hpp>` — `Scene`, `scenes::push/pop/replace`,
`nnh::run()` ([api/scene.md](docs/api/scene.md)). Full input (spec 003, implemented; demo `examples/input`):
`<nnh/input.hpp>` — buttons, `circle_pad()`/`c_stick()`, touch queries and events; PC keyboard, mouse,
gamepad ([api/input.md](docs/api/input.md)). 2D graphics (spec 004, implemented; demo `examples/sprites`):
`<nnh/texture.hpp>` — `load_texture()` from `nnh_add_game(... IMAGES ...)`; `<nnh/gfx.hpp>` — `gfx::draw`,
shapes, layers, `Camera2D`; recorded and submitted per screen so 3D can be added
([architecture/rendering.md](docs/architecture/rendering.md)). Text (spec 005, implemented; demo
`examples/text`): `gfx::draw_text`/`measure_text` with the built-in NNHGE font, identical on every system;
debug text uses it too ([api/text.md](docs/api/text.md)). Assets (spec 007; demo `examples/sprites`):
`nnh_add_game(... ASSETS assets)` packs a folder (romfs on 3DS, a folder next to the PC program);
`<nnh/assets.hpp>` reads files by case-sensitive path, `load_texture("art/hero")` loads images
([api/assets.md](docs/api/assets.md)). Audio (spec 008, implemented): `<nnh/audio.hpp>` — `load_sound("sfx/jump")` (WAV/Ogg from
assets), `audio::play` voices with volume/pan/pitch/priority, groups and master, `SoundFinished`; streamed
`music::play`/`crossfade` with loop points and fades, `MusicFinished`; Ogg via
vendored `third_party/stb_vorbis`; PC output via SDL 3 + a software mixer, 3DS via ndsp (streamed tracks read ahead by a platform thread, D75,
console checks passed: contract `asset_read_ahead`, pure ring `engine/platforms/shared/read_ahead_ring.*`); demo
`examples/audio` ([api/audio.md](docs/api/audio.md)).
Audio for speech and mixing (spec 035 part A, implemented, Linux checks passed, `speech.nnhs` passed on the console, **the console bench pending**; D60;
experimental parts of `<nnh/audio.hpp>`; demo `examples/audio`'s speech page): `AudioGroup::Interface`
(`kAudioGroupCount` 4); a duck factor per group apart from its volume (voice × group × duck × master) — `audio::duck`/
`release_duck`/`duck_level` and rules `duck_while(sounding, target, Duck)`/`stop_ducking` (≤ `kMaxDuckRules` 4, by
pair, lowest wins, paused voices don't sound); `Duck` times in seconds → whole 60 Hz frames (`src/audio/ramp.hpp`,
`duck.*`), stepped by `mix_frame.cpp` (`"audio mix"` scope, registered on first use) also during transitions, held
under the debug pause; `audio::fade`/`fade_out` (no event), `audio::position` (contract `voice_position()`);
`SoundChannel` (one voice, quiet replacement with `cut_fade`); `music::play/crossfade(const Sound&)` (a memory source of
`MusicTrack`, `music_memory.cpp`; reset stops it quietly, reload goes on at the same sample); `audio::sound_info(path |
bytes)` (`sound_facts.cpp`, bounded, fuzz target `fuzz_sound_facts`); `kMaxSoundBytes` public; self-check `2611094F`.
Dialogue lines and cutscenes (spec 036 part A, implemented, console and Linux checks passed, budgets
set; D62, D63; demo `examples/dialogue`, guide [dialogue and cutscenes](docs/guides/dialogue-and-cutscenes.md)):
`<nnh/dialogue.hpp>` (experimental) — `DialogueQueue::create(desc)` (one block, tag `dialogue`: line records + a FIFO
text ring, `src/dialogue/text_ring.*`), `say`/`cut`/`advance` (whole, then end; `advance_ends_line`)/`clear`/
`update` or `bind(scene)` (D30), `set_paused`, `refresh`; texts copied, borrowed or keys resolved when a line starts;
a line's frames (`line_timing.*`): explicit, else the clip's `ceil(frames × 60 / rate)` from its sound slot + tail, else
base + per character (no spaces) with a minimum, `FrameTime` settings rounded once (defaults 72/3.3/150/18, breath 24,
whole 42 before the end); reveal `BeforeEnd` or `Fixed`; the voice on the block's `SoundChannel` (`queue_voice.cpp`);
opt-in events with a tag; `Cinematic` (a value: bars on layer 13 by `cinematic::bar_rects`, the fourth D38 blocker
`InputBlocker::Cinematic` counted over active modes, advance/skip from the raw buttons, skip a request, D30 exit ends
it); `dialogue::draw_subtitle` (pages of the line, `subtitle.cpp`). `<nnh/gfx.hpp>` (stable): `TextOptions::first_line`/
`line_count`/`max_chars` (D63: the whole text's layout, `src/text/text_window.hpp`; the reveal unit is code points but
CR and LF, spaces dropped at a wrap counted), `gfx::measure_lines`; `Ui::set_reveal_chars` (`ui_reveal_chars.cpp`).
A queue-only program links no drawing (ctest `dialogue_queue_only_links_no_drawing`, pc-release); self-check `30B775F9`.
Collision and tilemaps (spec 012, implemented; demo
`examples/platformer`): `<nnh/collision.hpp>` (pure, only `<nnh/math.hpp>`) — box queries, `collision::move`
through a `Grid` the game describes (its own `Cell` array or a callback; solid and one-way cells, no tunnelling),
`contacts`, `cells_touching` ([api/collision.md](docs/api/collision.md)); `<nnh/tilemap.hpp>` — `Tilemap::create`
(one block, fixed capacities), tilesets, layers, `set_tile`/`fill`, objects, typed properties, animated tiles,
`collision_grid()`; `load_tilemap("levels/level1")` loads a map the build converted from a Tiled `.tmj` in `ASSETS`
(`nnh-assetc`, D27; refusals print `file: reason`; fixtures in `tests/data/maps/`); `gfx::draw_tilemap` draws tile
batches (D26, needs `AppConfig::gfx.max_tiles`, 0 by default; Old 3DS: 4 full layers + 300 sprites at 60 Hz)
([api/tilemap.md](docs/api/tilemap.md), guide [levels.md](docs/guides/levels.md)).
Collision layers and queries (spec 019, implemented; D34; demo `examples/queries`): in
`<nnh/collision.hpp>` — `Layers` (32 bits, the game's own enum), `detects(mask, layers)`, `box_view(...)` over the
game's own arrays (structs by member pointer), `QueryFilter`; `raycast`/`raycast_all` against grids (exact walk: no
tunnelling, no corner leaks) and boxes, `cells_crossed`, `line_of_sight`, `box_cast`, `boxes_at`,
`boxes_overlapping`, `cell_at`; no allocation, the same bits everywhere ([api/collision.md](docs/api/collision.md)).
Tilemaps: layer sets per `collision` layer and solid/one-way tile (Tiled `collision_layers`), `collision_grid(mask)`
([api/tilemap.md](docs/api/tilemap.md#collision-layers)). The platformer uses layered coins and turrets.
Pathfinding on grids (spec 025, implemented, console and Linux checks passed; D40;
demo `examples/pathfinding`):
`<nnh/pathfinding.hpp>` — `PathMap::create(path_map_desc(grid))` (one block, 1 byte per cell: blocked or weight 1..255,
agent sizes 1..4), `sync(grid[, region], PathWeights)` from any `collision::Grid` (a tilemap's `collision_grid(mask)`;
weights from a `path_cost` tile property through a per-tile-id table), `set_cell`/`fill`, `version()`, `Diagonals`
(Never/Always/AtLeastOneWalkable/OnlyIfNoObstacles); `PathSearcher` — integer A* with a fixed total order (f, lower h,
most recent push; N E S W NE SE SW NW; strictly lower g), `find` or `begin`/`step(n)` (stale flag), `max_expanded`,
`partial`, `heuristic_scale`, `path`/`path_points`, `reached`/`expanded`/`cost_to`; `smooth_path` (spec 019's walk in
integers), `cells_to_points`; `DistanceField` (multi-goal Dijkstra, double-buffered, `next`/`next_point`);
`PathFollower`. No allocation after creation; golden `1C0B5992` ([api/pathfinding.md](docs/api/pathfinding.md)).
Entities, tags and object pools (spec 020, implemented, console and Linux checks passed; D35; demo `examples/entities`):
`<nnh/pool.hpp>` — `Pool<T, N>` (inline, no allocation) and `Pool<T>::create(n)` (one block), `Handle<T>` (16-bit slot
+ 16-bit generation: stale use detected), lowest free slot, released slots quarantined until `flush()`, `items()`/`each`
in slot order ([api/pool.md](docs/api/pool.md)); `<nnh/entities.hpp>` — `World::create(desc, kinds)` (one block),
`component<T>(cap[, remove hook])` over the game's plain structs in stable-slot arrays, `spawn`/`destroy` (hooks first,
destroys from hooks queued), `add/get/has/remove<T>`, `each<A, B...>` (first kind's slot order, safe destroy/spawn
inside), `storage<T>()` views (box views read bodies in place, `owner(slot)`), tags `nnh::tag("enemy")` with
`find`/`first`/`each_tagged`; both bind to a scene through D30 (flush before update, clear after `on_exit`)
([api/entities.md](docs/api/entities.md)). The platformer's coins, turrets and sparkles are entities, its bullets a pool.
Prefabs (spec 021, implemented, console and Linux checks passed; D36; demo `examples/prefabs`): `<nnh/prefabs.hpp>` —
`PrefabLibrary::create(desc)` (one block), `add(name, {.base, .tags, .place = nnh::place(&Body::box), .on_spawn},
values...)` (FNV-1a names, a colliding name refused; variants flattened at registration, unreplaced values shared),
`find(name)` → `Prefab` handle, `spawn(world, p[, at])` / `spawn_with(world, p[, at], overrides...)` — bit for bit what
`spawn`/`add<T>(e, value)`/`add_tag` make, all or nothing through one entities-internal reservation
(`src/entities/entities_internal.hpp`), `WhenFull::Assert|Miss` — hooks with `SpawnInfo`, `spawn_map_objects(world,
map)` (a Tiled object's `prefab` property, else its type; unknown explicit names a loud level error; only
`prefab_map.cpp` includes the tilemap header), values from data assets by pattern ([api/prefabs.md](docs/api/prefabs.md),
guide [levels.md](docs/guides/levels.md#placing-prefabs-in-tiled)). The platformer's coins, turrets and sparkles are
prefabs (replay lines unchanged); the example's self-check (golden `7BB7901E`) compares prefab spawns with hand-written
ones over 50 000 operations.
Scene tree and transforms (spec 022, implemented, console and Linux checks passed, budgets set; D37; demo `examples/hierarchy`):
`<nnh/transform.hpp>` (only `<nnh/math.hpp>`) — `Transform2D`, `WorldTransform2D` (affine map + drawing values),
`compose`/`to_world`/`transform_point`/`inverse`/`relative`/`bounds`, `sin_cos` (libm-free, exact quarter turns
`kQuarterTurn`…), the same bits everywhere ([api/transform.md](docs/api/transform.md)); `<nnh/hierarchy.hpp>` — the
engine's one component kind `nnh::Node` (`node_component(cap)`), `Hierarchy` view: `attach/detach(…, KeepWorld|KeepLocal)`,
`can_attach`, queries, `each_descendant`, `propagate()` once per frame (update → pass → camera → draw), `world_now`,
destroying a parent destroys its children; prefabs with children (`nnh::child()`, `spawn_under`); `gfx::draw(screen,
tex, world, options)` ([api/hierarchy.md](docs/api/hierarchy.md)). The platformer's turrets have barrel children.
Tweens and timers (spec 015, implemented; demo `examples/tweens`): `<nnh/tween.hpp>` — 19
libm-free easings (same bits everywhere), `nnh::Timer`, `TweenSet` (float/Vec2/Color by pointer or setter, loops,
yoyo, sequences, `after`/`every`, callbacks or your own finish events) on the frame clock (`Frames`/`FrameTime` in
`<nnh/time.hpp>`); a set built with `{*this, ...}` in a scene is updated and cleared by it (D30, scene attachments)
([api/tween.md](docs/api/tween.md)).
Data assets (spec 014, implemented; D29; demo `examples/data`): `<nnh/data.hpp>` — plain
structs + `NNH_DATA_TYPE(Enemy, "enemy", NNH_DATA_FIELD(hp, .min = 1), ...)` in a schema source named in
`nnh_add_game(... DATA_SCHEMA data_types.cpp ASSETS assets)`; hand-written TOML-subset files `assets/enemies/goblin.enemy`
checked by the build (`nnh-assetc data`/`data-index`, `file:line: reason`, fixtures in `tests/data/data_assets/`) and
converted; `data::load("enemies/goblin", e)`, `count<T>`/`name<T>`, `Ref<T>`/`TextureRef` + `data::path(ref)`;
allocation-free once the index `.nnh_data` is loaded. Schema sources compile for the host too: declarations only
([api/data.md](docs/api/data.md)).
Sprite animation (spec 016, implemented; demo `examples/animation`): `<nnh/animation.hpp>` —
`SpriteLibrary` (one block, tag `animation`: frames, clips, markers, a state machine), a 64-byte `SpriteAnimator` per
sprite (`update()` on the frame clock, notices by callback or returned view, `draw_options()`); `<name>.ase.json`
Aseprite exports → `nnh-assetc sprite` → `load_sprite_library("<name>")` (D31; fixtures in `tests/data/aseprite/`)
([api/animation.md](docs/api/animation.md)).
Particles (spec 024, implemented, console runs done, budgets set; D39; demo `examples/particles`): `<nnh/particles.hpp>` —
`ParticleEmitter::create(desc, capacity)` (one block, 48 B per particle), one plain `ParticleDesc` (rate, bursts,
one-shots, shapes, cone/outward directions, gravity, damping, spin, colour/size keys over life, sprite frames, world or
local space), `emit`/`emit_at`, `update()` once per frame or `bind(scene)` (D30), `draw(screen[, texture])` = one
draw-list command expanded at submit under `AppConfig::gfx.max_particles` (0 by default); seeded counter-based
randomness, the same bits on PC and 3DS (self-check golden `C5EF1A84`); presets are a game-declared data type turned
into a `ParticleDesc` ([api/particles.md](docs/api/particles.md)). The platformer's dust, puffs and muzzle flashes
(`level_effects.*`) leave its replay lines unchanged.
Input actions (spec 017, implemented; demo `examples/actions`): `<nnh/actions.hpp>` —
`ActionSet` of button/axis/vector actions with up to 4 bindings each (buttons, stick directions, sticks, composites,
touch areas), contexts bound to scenes, `pressed`/`vector`/`held_frames`/repeat and `ActionPressed` events in the same
frame (D32 after-input hook), listen/conflicts/reset for a controls screen, `NNHB` overrides saved with `nnh::save`
([api/actions.md](docs/api/actions.md)).
Save data with versions (spec 027, implemented, Linux and console checks passed, budgets set; D45, D46; demo `examples/saves`):
`<nnh/saves.hpp>` — `NNH_SAVE_TYPE(Progress, "progress", NNH_SAVE_VERSION(3), NNH_SAVE_STEP(1, from_v1), ...,
NNH_SAVE_FIELD(member, id), NNH_SAVE_RETIRED(ids...))` in the struct's namespace (tables found by ADL; ids, retired ids
and a complete step chain checked at compile time), `NNH_SAVE_STRUCT`, `NNH_SAVE_SUMMARY`; `save::store`/`load` with a
`Buffer<T>` (`max_size<T>()`), `encode`/`decode`, `info`/`exists`/`remove`; a self-describing format inside spec 002's
`NNHS` container (same bytes on PC and 3DS), the whole file validated first, exact conversions, a `Report`
(unknown/dropped/adjusted, backup), the backup on any damage, `OldFields` for steps, a Debug dump and `NNH_SAVE_DUMP`;
golden files in `tests/data/saves/`, fuzz target `fuzz_saves` ([api/saves.md](docs/api/saves.md)).
Game fonts and localization (spec 029, implemented, console and Linux checks passed, budgets set; D49, D50; demo
`examples/localization`): `<nnh/font.hpp>` — `load_font("fonts/body_16")` of a `.nnhfont` the build baked from a
`<name>.font` description (TTF/OTF via vendored host-only `third_party/stb_truetype`; size, named character sets, the
characters of chosen languages' strings, outline, ≤ 3 fallbacks, a packed licence) or a BMFont `.fnt` (pages via
`third_party/stb_image`, PNG only) — `nnh-assetc font`; 4-bit coverage pages through the contract's `texture_create_alpha`;
a 32-entry refcounted table reached through `g_font_resolve` (no font code linked without `load_font`); `TextOptions::font`,
`wrap_width`, `max_lines` (`…`), `outline_color`, `gfx::measure_text(utf8, options)`, `measure_chars`, `font_metrics`;
one shared wrapper (`src/text/text_wrap.*`: spaces, CJK, kinsoku) used by gfx and the UI's pixel seam (`Ui::set_font`,
`UiFont::Slot0..7`) ([api/fonts.md](docs/api/fonts.md)). `<nnh/localization.hpp>` — `nnh_add_game(... LANGUAGES en pt-BR ja
BASE en [STRICT_STRINGS])` with `strings/<code>.strings` (or `strings/<code>/*.strings`) checked by `nnh-assetc strings` /
`strings-index` (keys, placeholders, CLDR 46 plural forms, glyph coverage by the language's font roles, `qps` in Debug) into
`strings/<code>.nnhstr` + `.nnh_loc`; `loc::start/stop`, `tr`, `format` + `arg`/`arg_key`, `set_language` (next frame, D32
hook), `follow_system`, `LanguageChanged`, `use_fonts`/`font(role)`, `apply(ui, roles)`, `dump`/`set_show_keys`;
`system::language()` (3DS CFGU, `NNH_SIM_LANGUAGE`, script command `language CODE|off`) ([api/localization.md](docs/api/localization.md),
guide [localizing-a-game.md](docs/guides/localizing-a-game.md)). Tests build tables with `tests/loc/loc_fixture.hpp`.
Camera helpers (spec 018, implemented; D33; demo `examples/camera`): `<nnh/camera.hpp>` —
`nnh::CameraRig`, a 128-byte value per view: `update(target)` once per frame after moving the target (one 60 Hz
frame, bit-identical on PC and 3DS), `apply()` writes `Camera2D`; dead zone in screen pixels, per-frame smoothing,
limits (`set_limits(map.bounds())`), seeded trauma shake, zoom about the centre, `CameraLayout::TallWorld` (both
screens as one world) or two rigs for two views, `to_world`/`to_screen`, `debug_draw()`. `Camera2D::zoom` (0.5–4)
is applied by core to sprites, text, shapes and tile layers (snapped tile edges, row chunks below zoom 1; zoom 1
byte-identical) ([api/camera.md](docs/api/camera.md), [gfx.md#zoom](docs/api/gfx.md#zoom)).
Scene transitions (spec 023, implemented, console runs done, budgets set; D38; demo `examples/transitions`):
`<nnh/transition.hpp>` — `transition::replace/push/pop/cover(scene, {.effect, .reveal, .bottom, .tall, .out, .hold,
.in, .out_ease, .loading, .on_covered, .on_finished, .publish, ...})`: out → covered (the stack change through spec
001's deferred path, `on_covered`, a loading step per frame, the hold) → in, whole 60 Hz frames, easings from
`<nnh/ease.hpp>`; effects `fade/wipe/split/blinds/iris/custom/none` as integer rectangles on layer 15 (`ignore_camera`),
per screen or across both (`tall`), `reveal_at` for the reopening iris; no scene updates during a transition unless
`update_out/update_in`; game input blocked at its source (`input::set_blocked` too; held controls wait for release);
queries `running/phase/coverage/...`; pure `effect_rects/draw_effect`. Run by a scene-stack hook (one null check);
self-check `BFE1D810` ([api/transition.md](docs/api/transition.md)). The platformer's doors use a tall iris
(`PLATFORMER_DEMO=doors`, `tests/doors.nnhs`).
3D foundation (spec 026, part 026a mono implemented, console and Linux checks passed, budgets set; 026b stereo implemented, console and Linux checks passed, budgets set; D41–D44, D47; demo
`examples/models`): `<nnh/math3d.hpp>` — `Vec3`, `Quat`, `Mat4`, `Transform3D`, `look_at`, `perspective`, `slerp`… with
the same bits on PC and 3DS ([api/math3d.md](docs/api/math3d.md)); `<nnh/mesh.hpp>` — `create_mesh`, `make_cube/plane/
sphere`, `load_mesh("models/ship")` from glTF 2.0 converted by `nnh-assetc mesh` into quantised `.nnhmesh` (fixtures in
`tests/data/gltf/`), `Material3D` ([api/mesh.md](docs/api/mesh.md), guide [models.md](docs/guides/models.md));
`<nnh/gfx3d.hpp>` — `Camera3D`, `Lighting` (ambient + 4), `gfx3d::draw` recorded like 2D and drawn between the 2D layers
at the world layer (default 8), opaque then blended back to front, culling, `to_screen`/`screen_ray`, stats, probes
([api/gfx3d.md](docs/api/gfx3d.md)); on by `AppConfig::gfx.max_draws_3d` (default 0: a 2D game links no 3D code); the
simulator draws 3D with the engine's CPU rasteriser (`engine/platforms/shared/raster3d/`), the 3DS with citro3d
(`engine/platforms/3ds/shaders/mesh3d.v.pica`).
3D presentation (spec 040 part A, implemented, console and Linux checks passed, AC-10's targets not all met; D64, experimental; demo `examples/models`
presentation page, UP in the showcase): `gfx3d::reserve_billboards(n)` (load time: records + two dynamic meshes, 104 B heap
+ 184 B linear each) and `draw_billboard(screen, Billboard, options)` (screen/axis facing, size in world units or
pixels, region, tint, rotation, pivot; placed with the frame's camera in `billboard_batch.cpp`, consecutive ones with
the same material, group and fades one submission, quads written once a frame into the parity's dynamic mesh by
`billboard_write.cpp`); `make_quad(QuadDesc)` and `facing_rotation`; `AlphaMode::Add`; `DrawOptions3D::group`
(`Background`: first, camera-relative, rotation-only view scaled into the frustum, `background.cpp`; `Overlay`: last,
call order) with `Draw3D::depth = 1`; `near_fade`/`fade_start`/`fade_end` as a per-vertex alpha factor
(`Draw3D::fade`, `fades.cpp`; a draw that can fade is blended that frame); the order in `order.cpp` (groups optional,
spec 026's order bit for bit without them), the eye's loop in `pass_draws.cpp`; contract `mesh_create_dynamic`/
`mesh_dynamic_vertices`/`mesh_dynamic_written`; `Stats3D::submissions`/`max_billboards`; self-check `02D1A0A8`
([api/gfx3d.md](docs/api/gfx3d.md#presentation), guide [models](docs/guides/models.md#presentation-patterns)). Part B
(D65; implemented, console and Linux checks passed; pages `fog`, `grey`, script `tests/fog_grey.nnhs`): `gfx3d::set_fog`
(`Fog3D`: linear start..end towards a colour, per screen; `Material3D::fog = false` opts out, background never
fogged) through `Pass3D`'s fog fields and one 128-entry table (`engine/platforms/shared/raster3d/fog_table.*`) that
the rasteriser reads as the fog unit does and the 3DS loads into it, the pass in W-buffer mode
(`engine/platforms/3ds/src/fog_grey_3ds.cpp`); `set_saturation(screen, s)` and `DrawOptions3D::saturation` (−1 = the
screen's) as `Draw3D::saturation` (a byte), Rec. 601 grey, combiner stages 3–5 with mask `0x4` on the 3DS; the
rasteriser's order shading → saturation → fog → blend, both off = part A's bytes.
Stereo comfort and 2D at a depth (spec 041 part A, implemented, console and Linux checks passed, the readout's
cost over target; D66, D67, experimental; demo `examples/models` comfort page, RIGHT in the showcase): `<nnh/gfx3d.hpp>` —
`view_depth`, `parallax` (runs `make_eyes`' projections: the per-eye `to_screen` difference bit for bit),
`depth_at_parallax`, `pixels_per_unit`, `visible_size`, `set_stereo_intent`, `comfort_depth` (`stereo_math.cpp`, pure,
no `init()`); `StereoSettings::max_pop_out`/`max_behind`/`comfort_fade` (`comfort.cpp`: the separation capped by
`max_behind`; the comfort depth is each eye's near plane in `make_eyes` and spec 040's near pair moved out to it in
`record_fades`/`billboard_run_fades`, background untouched; no limits = spec 026's matrices bit for bit);
`set_layer_depth` (`layer_depth.cpp`, resolved per frame); `set_hud_zones`/`stereo_readout` (Debug/Development, Release
zeros: spheres → parallaxes in `stereo_readout.cpp`, state in `stereo_readout_state.cpp`, its own "stereo readout" scope,
the overlay's Stats line through `Gfx3DOps::stereo_line`). `<nnh/stereo.hpp>` (new): `set_layer_parallax`/
`layer_parallax`/`reset_layers` (`gfx/stereo_layers.cpp`, `GfxState::layer_parallax`/`layer_depth`), `ParallaxScope`
(the draw list stamps `DrawCommand::parallax`, int16 1/16 px, its flags now bit-fields: still 72 B), `eye_shift`
(whole pixels, the right eye takes the odd one; `gfx/stereo_shift.cpp`); the 3D pass moves the built top pass per eye
(`stereo_2d_left/right`, items in place, tile quads by `TileBatches::expand(dx)`, particles by the ops' `dx`), clamped
to the limits; budgets once, debug pass unmoved; `GfxState::item_parallax` only with 3D on. `nnh`: `screenshot NAME
anaglyph` (`stereo_pictures.cpp`, `script_runner_stereo.cpp`: `-top-anaglyph.png`, `-top-sbs.png`), `nnh run --pc --eye
left|right|anaglyph` (`NNH_SIM_EYE` now wins over nnh run's left eye). Self-check `84ADFF09`
([api/stereo.md](docs/api/stereo.md), [gfx3d.md#comfort](docs/api/gfx3d.md#comfort), guide
[models](docs/guides/models.md#comfortable-stereo)). Part B (stereo for 2D-only games) after the console run.
Cheap static 2D (spec 039 part A, implemented, console and Linux checks passed, budgets set; D68, D69; experimental):
`<nnh/text_cache.hpp>` — `TextCache::create(desc)` (one block, tag `text_cache`, + `pages` coverage pages of `page_size`
made by `texture_from_page`), `add(CacheText copy|borrow|key, shape)` lays the text out with `draw_text`'s own code
(`src/text_cache/line_strips.hpp`) and composes each line at scale 1 into a glyph strip and an outline strip
(`compose.*`: built-in bits 0/255, game glyphs read back by the contract's `texture_read_alpha`; overlaps in 17ths),
shelf-packed (`strip_packer.*`, `span_alloc.*`); `draw(screen, entry, pos, TextOptions)` = one sprite per line and layer
(shadow = the glyph strip one scaled pixel down-right) at `draw_text`'s positions, colours at the draw, `first_line`/
`line_count` windows, `max_chars` by glyphs; full pixels, a colour font, a hollow box or a released font draw with
glyphs (`Fallback`), logged once at the next frame with a capacity replay (`capacity.*`); `set` in place when it fits,
`release` quarantined to the next frame, `bind(scene)` (D30); keyed and game-font entries follow `g_text_epoch`
(`src/text/text_epoch.*`, bumped by loc and font reloads). `<nnh/texture_pixels.hpp>` — `create_texture(w, h, rgba)`
(load_texture's rules, `TextureData::made_in_code`), `update_texture(t, rect, rgba, pitch)` (checked; between frames
`gpu_wait_if_between_frames()` in app.cpp), `texture_pixel_stats()`; contract `texture_update`/`texture_read_alpha`
(`texture_update_<system>.cpp`). `nnh`: `.nnhs` `expect-same-picture A B` (`script_runner_pictures.cpp`,
`picture_compare.*`). `mem::kMaxTags` 48. Demos: `examples/text` (Y cached page, X HUD bench), `examples/pixels`
(self-check `FBD3587B`) ([api/text-cache.md](docs/api/text-cache.md), [api/texture-pixels.md](docs/api/texture-pixels.md)).
UI widgets (spec 028, implemented, console and Linux checks passed, budgets set; D48; demo `examples/ui`, guide
[menus](docs/guides/menus.md)): `<nnh/ui.hpp>` — `Ui::create(desc)` (one block, 88 B per widget on the 3DS, roots per
screen), widgets built in code under a parent (`label` with wrap/`...`/typewriter reveal, `image`, `progress`, `panel`
(solid or 9-slice), `spacer`, `button`, `toggle`, `slider`, `choice`, `list` (a row pool filled by the game's `fill`
only for rows coming into view; `columns > 1`: a grid), `vbox`/`hbox`/`grid_box`/`stack`/`scroll_box`), `UiWidget`
generational handles, game `UiKey`s; integer layout only when dirty (stretch ratios, nine-point anchors, completed at
`draw()` for changes after `update()`); focus by D-Pad/Circle Pad (repeat 24/6, wrap on a fresh press, neighbours, a
geometric fallback, disabled skipped or inert → `Refused`, default and remembered focus), modals and `prompt`; touch on
the bottom screen; `update()` (or `bind(scene)`, D30) → `results()`/`activated(key)`/callbacks/opt-in bus events;
controls held when a UI becomes active are ignored; text sources (copy, `borrow`, `key` + resolver, `text_changed()`:
the localization seam); `UiStyle`/`UiTheme` per state (`ui::default_theme()` art-free); `draw()` = public gfx calls on
layer 14 with `ignore_camera`; `use_actions` adapter linked only when called. Self-check `30400DA6`
([api/ui.md](docs/api/ui.md)).
Live values (spec 030, implemented, console and Linux checks passed, budgets set; D51, D52; demo `examples/live`, guide
[tuning your game](docs/guides/tuning-your-game.md)): `<nnh/live.hpp>` — `live::tune(name, &value, {.min, .max, .step}[,
OnChange])` for float/int/bool/Color/enum by pointer (the value then is the default), `live::action`, `live::watch`
(read only when shown or followed) and `live::show` (per frame); RAII `Handle` (`changed()` on the one frame a change
landed, `reset()`); one block (tag `live`) at the first registration, `live::configure()`; changes from the panel and `nnh`
apply at the start of the next frame; the overlay's Tunables and Watches pages (SELECT + R) take the controls (DevPanel
blocker), edited by buttons and touch; pause and step in core (SELECT + Y / SELECT + X, the simulator's Pause/F10,
`live::pause()`), the held frame drawn again while paused; `nnh` typed commands and `.nnhs` `set`/`reset`/`action`/`dump`/
`pause`/`resume`/`step`/`expect-value`, dumps saved as `build/logs/<game>-<date>-<time>-tunes.toml`, `nnh run --tunes FILE`
/ `--hold` (a held start); Ryu's `f2s` (`third_party/ryu`) prints floats; Release: every call an empty inline
([api/live.md](docs/api/live.md)). The platformer's movement and camera numbers are tunables.
Deterministic game-logic kit (spec 037, implemented, console and Linux checks passed, budgets set; D58, D59;
experimental; demo `examples/determinism`, guide [determinism](docs/guides/determinism.md)): six small headers, each
standing alone — `<nnh/random.hpp>`: `nnh::Random` (PCG32, 16 bytes, `next`/`below`/`range`/`unit`/`chance`/`sign`,
public `state`/`inc` to save) and the stateless `nnh::hash(seed, a, b, c)`/`hash_unit` ([api/random.md](docs/api/random.md));
`<nnh/checksum.hpp>`: `nnh::Checksum` (FNV-1a 32; integers, floats by bits with every NaN folded as one, any other type
through `nnh_checksum_feed(Checksum&, const T&)` found by ADL, so a padded struct can't be folded whole) and `hex8`
([api/checksum.md](docs/api/checksum.md)); `<nnh/smooth.hpp>`: `approach` and `smooth` that **land** on their target and
never pass through subnormal floats, for `float`, `Vec2` and angles ([api/smooth.md](docs/api/smooth.md));
`<nnh/step_clock.hpp>`: `StepClock` (whole-fraction rates: 3/10 slow motion, `hold(n)` hit-stop, integers only), `blend`
and `Stepped<T>` to draw between two steps ([api/step-clock.md](docs/api/step-clock.md)); `<nnh/logic3d.hpp>`: the
`Vec3`/`Quat`/`Transform3D` forms, the only one including `<nnh/math3d.hpp>`; `<nnh/floats.hpp>`: `floats::FlushScope`
(the console's float mode for host tests without `nnh::init()`), `subnormal_stats()`, `take_subnormal()`
([api/floats.md](docs/api/floats.md)). The float environment is a contract area (`nnh/platform/float_env.hpp`, callable
before `init()`; x86 `MXCSR` in `engine/platforms/shared/float_env_host.cpp`): Debug/Development simulators warn once,
with the frame number, when a frame's game code met a subnormal (`NNH_SIM_SUBNORMAL_WARN=all|off`), and
a run (and the engine's test runner) treats subnormals as zero, as the 3DS does, **by default** (`kFlushByDefault`, one
constant in `float_env_pc.cpp` and one in `tests/framework/float_mode.cpp`; the maintainer's decision B0, 2026-12-09);
`NNH_SIM_SUBNORMALS=keep` keeps them for a run, and tests stating a PC fact use `nnh::floats::FlushScope{false}`. Self-check golden `56A3FAFD`.
Measuring a frame (spec 038 part A, implemented, console and Linux checks passed; D70, D71; experimental parts of the stable
`<nnh/profile.hpp>` and `<nnh/memory.hpp>`; demos `examples/foundation` instruments + news check, `examples/models` frame
probe page (LEFT, `MODELS_DEMO=probe`)): `profile::FrameMeter` (a value; `update()` reads `last_frame_interval()`, the time
between two *present points* — right after the platform's wait, in game frames and paused ticks — `add()` any build;
frames rounded to whole `kDisplaySlot`s half up: slots lost, stalls ≥ 3 slots, late > 2 % over one; `verdict()`
`MeasuredOnly` in the simulator and Debug builds (`frames_judged()` = contract `frame_times_judged()` ∧ not Debug) unless
`strict`; `format()` ≤ `kMeterLineChars` 128) in `src/measure/` (slot_rule, frame_meter, meter_line, line_text.hpp);
four stamps per frame (`frame_stamps.*`, from app.cpp and dev_pause.cpp) → `frame_parts()` (game, load, submit, engine,
wait split into gpu_wait/idle by the contract's `gpu_frame_time`, 3DS `C3D_GetDrawingTime`, PC unknown; pure
`frame_parts.*`), `can_measure_gpu()`; `profile::scope(name)` by text; the headroom probe (`headroom_start/cancel/result`,
pure `headroom_search.*`: baseline, binary search on the grid, confirmations, step-downs, inconclusive;
`headroom_run.cpp` through a present hook: `busy()` right after each present point; `format(HeadroomResult)` in
`headroom_line.cpp`, shared with `nnh`); remote message Probe (18) and record ProbeResult (16) (`remote/probe_wire.*`,
`remote_probe.cpp`); `.nnhs` `headroom [window N] [grid MS] [strict] [expect >= MS] [within N]` (a barrier; a measured-only
result passes) and the typed `headroom` (`tools/nnh/src/remote/script_probe.*`, `script_runner_probe.cpp`); the `new`
count (`note_new()`, `new_calls_last_frame()`, `new_calls()`; `nnh_add_game(... COUNT_NEW)` links the object library
`nnh::count_new`, `count_new_hook.cpp`; the test framework's counter feeds it through `alloc_counter::on_new`);
`mem::region_reserved()`/`engine_targets_tag()` (contract `region_reserved`, `engine/platforms/shared/target_bytes.hpp`:
VRAM targets 1 036 800 bytes 2D, 1 996 800 with 3D, the PC the same) in `region_stats()`; the overlay's Frame page
(`frame_page.*`; SELECT + R: Stats → Frame → Tunables → Watches); `nnh-assetc mesh --report` → `nnh_meshes/<name>.txt`
(`tools/assetc/src/mesh_report.*`). The platformer's door, replay and gate runs use the engine's meter (its own copy is
gone). Release: the meter's arithmetic only, no stamp ([api/profile.md](docs/api/profile.md),
[memory.md](docs/api/memory.md#what-each-region-s-stats-count), guide
[testing on the console](docs/guides/testing-on-the-console.md#holding-60-hz)). Part B (the measured "Costs") next.
3D motion and collision (spec 042 part A, implemented, console and Linux checks passed, budgets
set; D72, D73; experimental; demo `examples/rail`, guide [models](docs/guides/models.md#moving-things-in-3d)):
`<nnh/curve.hpp>` — `Curve3::create(CurveDesc{points, count 4..1024, closed, up, samples_per_segment 8..64})` (one
block, tag `curve`; `bytes_for` + `create_in` over the game's storage allocates nothing; refusals name the point:
"point 3 repeats point 2"), a centripetal Catmull-Rom (`src/curve/curve_segment.cpp`: Barry-Goldman pyramid in
segment-local terms, phantom ends, closed wrap) with an arc table (Simpson per sample; `curve_locate.cpp`: binary
search or a hint walk, three Newton steps; worst step error on the uneven test path: S 8 0.36 %, 16 0.044 %, 32
0.020 %), `position_at`/`tangent_at`/`frame_at` (look_rotation's basis via `detail::look_basis`; along ±up the up is
±z), the param queries, `nearest(p)` / `nearest(p, near, window)` (`curve_nearest.cpp`, 24 golden-section steps);
`CurveCursor` (≤ 32 B: speed in units per second, `SpeedProfile` of `{from, speed, accel}` stretches, `advance()` =
one 60 Hz frame, `CurveEnd::Stop/Loop/Bounce`, `reached_end()` on one frame, a kept sample hint), golden `AD36DDF5`,
fuzz target `fuzz_curve_ops`. `<nnh/collision3d.hpp>` in `nnh::collision` — `Sphere`, `Aabb3` (moved from
`<nnh/mesh.hpp>`, which includes it), `Plane`, `Hit3`; `contains`/`overlaps` (squared distances, touching overlaps);
`raycast` against sphere/box/plane, `segment_cast`, `sphere_cast` (a tangent hits, a start inside hits at 0 with
`inside`, a zero-length segment is a point test; `src/collision3d/`); `SphereView`/`sphere_view` over the game's
spheres with spec 019's `Layers`, first, `_all` (sorted, total returned) and `spheres_overlapping`; golden `8D488E6F`.
`<nnh/tween.hpp>`: `Vec3` and `Quat` values (forward-declared; the Quat rules in `tween_quat.cpp` behind
`detail::tween_use_quat()`: short way, normalised, `by` = delta × start). `<nnh/data.hpp>`: `nnh::Vec3` fields (`at =
[x, y, z]`, `.min/.max` per component) and `data::MeshRef` (`model = "models/drone"`, checked by the index against
`.nnhmesh/.gltf/.glb` with "did you mean"; the index's fifth group in version 1's reserved field, version 2 written
only with models); the 16 KiB limit is checked by `check_schema` (`src/data/schema_size.cpp`: size, limit, three largest
members). Self-check `394CAD74` (50,000 operations, 0 `new`, 3D off).
Console remote (spec 013, implemented, D28; no game API): `nnh run <game> [--pc] --script <file.nnhs>` drives a
Debug/Development game over its log connection — buttons, sticks, touch, screenshots, log checks — and exits 0/1/2;
core side `engine/core/src/remote/`, contract `nnh/platform/remote.hpp`, PC side `tools/nnh/src/remote/`; scripts in
`examples/<name>/tests/*.nnhs` ([guides/testing-on-the-console.md](docs/guides/testing-on-the-console.md)).
Hot reload of assets (spec 031, implemented 2026-11-27; Linux checks and console runs 1 and 2 passed; D53, D54): interactive `nnh run <game> [--pc]`
watches the assets folder, builds `<game>_assets`, dry-runs `<game>` (a needed rebuild is refused) and sends the changed
outputs as one batch over the remote connection (payload messages 12–17, records 13–15); the game keeps them in
`.nnh_reload/` of its data folder and applies the batch whole at one point of a frame (`engine/core/src/reload/`,
`tools/nnh/src/reload/`); `<nnh/assets.hpp>` gains `reload_count()`, `reloaded()`, `reloaded_paths()`,
`AssetsReloaded`; textures, fonts, sounds, music, meshes, sprite libraries (animators rebind) and string tables swap
behind their handles, data assets and maps are announced, tunables on reloaded data follow the file (FR-23); `--no-reload`, typed `reload [PATH]`, script lines `swap-asset`/`restore-asset`/`expect-reload`,
`nnh restore-assets <game>` ([api/assets.md](docs/api/assets.md#hot-reload), guide
[editing assets live](docs/guides/editing-assets-live.md); demo `examples/reload`, scripts `tests/check.nnhs` (sums)
`tests/errors.nnhs` (refusals) and `tests/timing.nnhs` (save → frame, bench)).
New projects and the doctor (spec 033, built 2026-11-27; review, Linux pass and console run pending; D56; no game API):
`nnh new <name> [--title] [--author] [--engine <path>] [--unique-id <hex>]` writes a 12-file game project (a scene, a
sprite, a sound, text on both screens, `tests/smoke.nnhs`, a `.cia` set up, README) from the template embedded in `nnh`
(`tools/nnh/template/`, compiled by every PC build with tests as `nnh_template_check`, its script run by the ctest
`nnh_template_smoke`); names checked, exclusive creates, all or nothing; a checkout `nnh` writes an empty pin + guard and
prints the `NNHGE_ENGINE_DIR` lines, a release `nnh` (cache entries `NNH_RELEASE_ENGINE_URL`/`_SHA256`, spec 034) its pin.
`nnh doctor [--online] [--console <ip>] [--pc]` checks About, Simulator, 3DS, Optional, Console, Downloads and This
project through a probe seam (`tools/nnh/src/doctor/`), one `fix:` line per problem, exit 0/1/2, read-only, no network
without the options. `nnh --version` prints the version line (`build_info.*`); a protocol mismatch names both versions
and the fix (`protocol_mismatch.*`). Guides: [your first game](docs/guides/your-first-game.md),
[the nnh tool](docs/guides/nnh-tool.md#a-new-project-nnh-new).
Versions, the 1.x promise and releases (spec 034 part A, the tooling; D57; rc.1 and 1.0 are part B): `<nnh/version.hpp>`
holds the one version (five `NNH_VERSION_*` lines; `NNH_VERSION`, `NNH_VERSION_OF`, `nnh::version()`,
`version_at_least()`, `NNH_DEPRECATED`), read by CMake before `project()` (`cmake/nnh_version_read.cmake`;
`NNHGE_VERSION_LABEL`/`_STRING`), checked by `version_check.cpp`, logged at start in Debug/Development, shown by
`nnh --version`; bumped only by `scripts/release/set_version.cmake` ([api/version.md](docs/api/version.md)).
[api/stability.md](docs/api/stability.md) classifies every public header (stable / experimental: 3D, live values, the
hot-reload queries / not stable), checked by `docs_tool.py check`; constitution article XII; `tests/compat/v1/` (frozen
compile-only uses of the stable headers, built with the examples); deprecated `nnh_add_game()` keywords
(`cmake/nnh_deprecations.cmake`). `CHANGELOG.md` (each merge adds its Unreleased line; draft:
`docs_tool.py changelog --after NNN`). `scripts/release/` makes every asset (`--release|--preview|--snapshot`, only
below `--out`, never publishes); `.github/workflows/release.yml` (manual, dry run by default, a draft at most);
process and checklist: [releasing.md](docs/process/releasing.md).
Game projects outside the repository (spec 032, D55; guide [game projects](docs/guides/game-projects.md)): a game's own
`CMakeLists.txt` adds the engine by `FetchContent` (a hash-pinned archive; `NNHGE_ENGINE_DIR` → `FETCHCONTENT_SOURCE_DIR_NNHGE`
through the project's presets for a local engine) or `add_subdirectory` (submodule, copy), then `nnh_add_game()` works from any
of its folders (helpers use `CMAKE_CURRENT_FUNCTION_LIST_DIR` and the global property `NNH_PLATFORM`); `NNH_BUILD_EXAMPLES/
TESTS/APPS/TOOLS` default to `PROJECT_IS_TOP_LEVEL`; game targets get C++20 and the compiler cache; `NNHGE_VERSION*`; `nnh`
works in the nearest folder holding `nnh.toml` or the engine repository, checks presets first and passes `NNH_HOST_CXX` and
the override in MSYS form to 3DS configures on Windows. The core is archived from a response file in 3DS presets
(`engine/core/archive/`; `scripts/check_command_length.sh`). Proof: `tests/consumer/` and the ctests labelled `consumer`
(every PC ctest) and `consumer-full` (archive, override, submodule, pruned, wrong hash, options ON).

```
engine/core/include/nnh/<module>.hpp             public API for games (app, gfx, input, debug, ...)
engine/core/src/<module>/                        core implementation (app/, gfx/, input/, debug/, core/)
engine/core/contract/nnh/platform/<area>.hpp     platform contract (app, video, input, ...)
engine/platforms/<system>/src/<area>_<system>.cpp   platform libraries: pc (SDL3), 3ds (libctru+citro2d)
engine/platforms/fake/                           scriptable fake platform for tests (nnh/platform_fake.hpp)
engine/platforms/shared/                         code shared by platforms (stdio_fs.cpp)
engine/platforms/3ds/include/nnh/3ds/            3DS extension headers (system-only features)
tests/framework/  tests/<module>/                in-house test framework, unit tests mirroring core/src
tests/platform_conformance/                      contract tests run against every platform
tests/fuzz/                                      fuzz targets (mini-fuzz in nnh_tests; libFuzzer with NNH_BUILD_FUZZERS)
tests/consumer/  tests/consumer_tools/           a game project built against the engine by ctest (spec 032) and its driver
link/                                            nnh_link (spec 011): sockets, crypto, messages, pairing, sessions; PC + 3DS
apps/nnh-link/                                   NNH Link app (spec 011): pick a PC, pair, build and run from the console
tools/nnh/                                       the nnh command (spec 010): build, run on the console, install; test scripts (013); new, doctor (033)
tools/nnh/template/                              the nnh new template (spec 033): real files, embedded into nnh, built as nnh_template_check
tools/assetc/                                    nnh-assetc (specs 012, 014): Tiled .tmj → .nnhmap, data files → NNHD, .nnh_data; host-built in 3DS presets (NNH_HOST_CXX)
tools/data_schema/                               main() of each game's data schema program (spec 014, cmake/nnh_data.cmake)
examples/<name>/                                 one small program per feature (tests/*.nnhs: its test scripts)
specs/NNN-slug/                                  spec.md, plan.md, tasks.md
docs/                                            architecture/, process/, tech/, api/, guides/; plans/ and reviews/ (dated studies, spec analyses)
cmake/  scripts/                                 nnh_add_game(), engine options, SDL3 fetch, dkp.sh, docs tool
scripts/release/                                 release scripts (spec 034): source archive, prebuilt nnh, 3DS zip, sums, notes
tests/compat/v1/                                 the frozen 1.x compatibility check (spec 034), built with the examples
CHANGELOG.md                                     changes per release, for game developers (Keep a Changelog)
third_party/<library>/                           vendored, unmodified, pinned code (stb_vorbis)
```

CMake targets: `nnh::core`, `nnh::core_contract`, `nnh::platform_{pc,3ds,fake}`, and `nnh::engine`
(core + the preset's platform), which games link.

## Build

Prerequisites and setup: [docs/guides/getting-started.md](docs/guides/getting-started.md).
Maintainer's machine: WinLibs MinGW-w64 GCC + CMake + Ninja on PATH (Git Bash); devkitPro at `C:\devkitPro`.

```sh
cmake --preset pc-debug && cmake --build --preset pc-debug     # simulator (flavors: -debug, -dev, -release)
ctest --preset pc-debug                                        # unit tests
build/pc-debug/tests/nnh_tests.exe [--reverse] [name-filter...]  # tests, one line each (--reverse: other link order)
scripts/dkp.sh cmake --preset 3ds-release                      # 3DS configure (once)
scripts/dkp.sh cmake --build --preset 3ds-release              # → build/3ds-release/**/<game>.3dsx
scripts/dkp.sh cmake --build --preset 3ds-release --target dist   # → build/3ds-release/dist/<game>/ (.3dsx, .cia)
build/pc-debug/tools/nnh/nnh run hello                         # build, send to the console (HBL → Y), show its log
build/pc-debug/tools/nnh/nnh install audio                      # .cia over the network (FBI → Receive URLs)
NNH_PRESET=pc-debug build/pc-debug/tools/nnh/nnh run input --pc --no-build --script examples/input/tests/remote.nnhs   # test script in the simulator: nnh: PASS, exit 0
build/pc-debug/tools/nnh/nnh run input --script examples/input/tests/remote.nnhs   # the same on the console (HBL → Y); PNGs in build/logs/
build/pc-debug/tools/nnh/nnh serve                              # build server for NNH Link (spec 011)
NNH_LINK_DEMO=games NNH_EXIT_AFTER_FRAMES=20 NNH_SCREENSHOT=build/link.png build/pc-debug/apps/nnh-link/nnh-link.exe   # NNH Link screens
NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/shot.png build/pc-debug/examples/hello/hello.exe
SAVES_SHOT=saved NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/saves.png build/pc-debug/examples/saves/saves.exe   # SAVES_SHOT empty|saved|golden|backup; SAVES_DEMO showcase|check|bench; NNH_SAVE_DUMP=1
build/pc-debug/tools/nnh/nnh run saves [--pc] --script examples/saves/tests/check.nnhs   # golden v1-v3 sums, encode crc 11363B5C, backup, bench
ANIMATION_DEMO=check NNH_EXIT_AFTER_FRAMES=605 build/pc-debug/examples/animation/animation.exe   # showcase (default)|check|bench
PATHFINDING_SHOT=explored NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/path.png build/pc-debug/examples/pathfinding/pathfinding.exe   # explored|smoothed|field|partial|door-closed|door-open|big
build/pc-debug/tools/nnh/nnh run pathfinding [--pc] --script examples/pathfinding/tests/check.nnhs   # self-check 1C0B5992, doors, island, 2x2, bench
PLATFORMER_DEMO=bench NNH_EXIT_AFTER_FRAMES=90 NNH_SCREENSHOT=build/bench.png build/pc-debug/examples/platformer/platformer.exe   # level1 (default)|bonus|bench|gate|flips|replay
build/pc-debug/tools/nnh/nnh run platformer --script examples/platformer/tests/gate.nnhs   # tile gate on the console (Development, HBL → Y): bench: PASS/FAIL
build/pc-debug/tools/nnh/nnh run platformer --script examples/platformer/tests/level.nnhs  # levels + replay on the console: checksums = PC's, 60 Hz PASS/FAIL
build/pc-debug/tools/nnh/nnh run data [--pc] --script examples/data/tests/check.nnhs        # data assets: self-check checksum = PC's
PARTICLES_SHOT=explosion NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/fx.png build/pc-debug/examples/particles/particles.exe   # gallery|trail|explosion|touch|local|world|full
build/pc-debug/tools/nnh/nnh run particles [--pc] --script examples/particles/tests/check.nnhs  # self-check C5EF1A84, touch bursts, bench
QUERIES_DEMO=all NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/queries.png build/pc-debug/examples/queries/queries.exe   # first|all|cast|water|touch|check|bench
build/pc-debug/tools/nnh/nnh run queries [--pc] --script examples/queries/tests/check.nnhs  # rays, touches, self-check 4ACAA177, bench
build/pc-debug/tools/nnh/nnh run transitions [--pc] --script examples/transitions/tests/check.nnhs  # self-check BFE1D810, showcase, bench
build/pc-debug/tools/nnh/nnh run platformer [--pc] --script examples/platformer/tests/doors.nnhs   # ten door irises, 60 Hz PASS/FAIL (judged in Development builds; pc-debug only reports)
TRANSITIONS_SHOT=iris NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/iris.png build/pc-debug/examples/transitions/transitions.exe   # fade|wipe|split|blinds|iris|diamond|curtain|tall|loading
build/pc-debug/tools/nnh/nnh run prefabs [--pc] --script examples/prefabs/tests/check.nnhs  # room, touch spawns, self-check 7BB7901E, bench
build/pc-debug/tools/nnh/nnh run hierarchy [--pc] --script examples/hierarchy/tests/check.nnhs  # yard, self-check 23DB5C36, bench
build/pc-debug/tools/nnh/nnh run audio [--pc] --script examples/audio/tests/speech.nnhs   # speech page: ducks, channel, pause, self-check 2611094F
build/pc-debug/tools/nnh/nnh run audio [--pc] --script examples/audio/tests/bench.nnhs    # mix, streamed formats, memory (60 Hz judged in Development)
build/pc-debug/tools/nnh/nnh run audio [--pc] --script examples/audio/tests/verify.nnhs   # D75: read-ahead hits re-read and compared (console: 0 wrong); suspend.nnhs: HOME + 3 lid closes by hand (--keep-open)
AUDIO_DEMO=speech NNH_EXIT_AFTER_FRAMES=60 NNH_SCREENSHOT=build/speech.png build/pc-debug/examples/audio/audio.exe   # mixer (default)|speech|check|bench
build/pc-debug/tools/nnh/nnh run dialogue [--pc] --script examples/dialogue/tests/check.nnhs   # radio, pages, cutscene, self-check 30B775F9
build/pc-debug/tools/nnh/nnh run dialogue [--pc] --script examples/dialogue/tests/bench.nnhs   # queue/mode update costs, 60 Hz (judged in Development)
DIALOGUE_SHOT=pages NNH_EXIT_AFTER_FRAMES=100 NNH_SCREENSHOT=build/pages.png build/pc-debug/examples/dialogue/dialogue.exe   # radio|pages|cutscene; DIALOGUE_DEMO=check|bench
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/check.nnhs   # 3D: self-check A3BF4EDF, probe pixels, to_screen
MODELS_DEMO=check NNH_EXIT_AFTER_FRAMES=70 build/pc-debug/examples/models/models.exe     # showcase (default)|check|bench|smoke
UI_SHOT=options NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/ui.png build/pc-debug/examples/ui/ui.exe   # title|options|list|grid|dialog|modal|theme2
build/pc-debug/tools/nnh/nnh run ui [--pc] --script examples/ui/tests/check.nnhs   # self-check 30400DA6, the showcase by buttons and touch, bench
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/stereo.nnhs  # stereo: slider 1, both eyes, golden B3550D40
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/presentation.nnhs  # spec 040: self-check 02D1A0A8, probes mono + stereo, pages
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/presentation_bench.nnhs  # spec 040 costs (judged on the console)
MODELS_SHOT=overlay NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/overlay.png build/pc-debug/examples/models/models.exe   # billboards|additive|overlay|nearfade|sky|fog|grey
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/fog_grey.nnhs   # spec 040 part B: fog and grey probes, both eyes
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/comfort.nnhs   # spec 041: self-check 84ADFF09, readout at the cut, anaglyph PNGs
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/comfort_bench.nnhs   # spec 041 costs (judged on the console; MODELS_BENCH_FRAMES)
NNH_SIM_SLIDER=1 MODELS_SHOT=comfort NNH_EXIT_AFTER_FRAMES=130 NNH_SCREENSHOT=build/comfort.png build/pc-debug/examples/models/models.exe   # NNH_SIM_EYE=left|right|anaglyph
build/pc-debug/tools/nnh/nnh run models --pc --eye anaglyph   # the simulator's window shows the anaglyph (or right)
build/pc-debug/tools/nnh/nnh run localization [--pc] --script examples/localization/tests/check.nnhs  # languages, self-check 21809981, bench
LOC_SHOT=ja NNH_EXIT_AFTER_FRAMES=200 NNH_SCREENSHOT=build/ja.png build/pc-debug/examples/localization/localization.exe   # title|options|dialog|shop|gallery|ja|ru|qps|pages; LOC_DEMO=check|bench; NNH_SIM_LANGUAGE=ja
NNH_SIM_SLIDER=1 NNH_SIM_EYE=right NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/right.png build/pc-debug/examples/models/models.exe   # left|right|anaglyph
build/pc-debug/tools/nnh/nnh run text [--pc] --script examples/text/tests/cached.nnhs   # spec 039: glyphs and cache the same picture (expect-same-picture)
build/pc-debug/tools/nnh/nnh run text [--pc] --script examples/text/tests/cached_bench.nnhs   # the HUD by glyphs and cached (gain judged on the console)
TEXT_DEMO=cached NNH_EXIT_AFTER_FRAMES=31 NNH_SCREENSHOT=build/cached.png build/pc-debug/examples/text/text.exe   # cached|cached_bench
build/pc-debug/tools/nnh/nnh run pixels [--pc] --script examples/pixels/tests/check.nnhs   # an update after the draws shows that frame, self-check FBD3587B
build/pc-debug/tools/nnh/nnh run pixels [--pc] --script examples/pixels/tests/bench.nnhs   # 8x8 every frame, 64x64, cost per pixel (Q9 spike on the console)
PIXELS_DEMO=check NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/pixels.png build/pc-debug/examples/pixels/pixels.exe   # showcase|check|bench
build/pc-debug/tools/nnh/nnh run live [--pc] --script examples/live/tests/check.nnhs   # live values: sets, expect-value, pause/step, self-check 7A849F13, bench
LIVE_SHOT=tunables NNH_EXIT_AFTER_FRAMES=30 NNH_SCREENSHOT=build/live.png build/pc-debug/examples/live/live.exe   # stats|tunables|watches|colour|paused; LIVE_DEMO=check|bench
build/pc-debug/tools/nnh/nnh run live [--pc] --tunes build/logs/<game>-<date>-<time>-tunes.toml   # start held with a dump's values
build/pc-debug/tools/nnh/nnh run determinism [--pc] --script examples/determinism/tests/check.nnhs   # the kit: frame sums, self-check 56A3FAFD, bench (also probe.nnhs; subnormals.nnhs is PC only)
DETERMINISM_SHOT=slow NNH_EXIT_AFTER_FRAMES=60 NNH_SCREENSHOT=build/slow.png build/pc-debug/examples/determinism/determinism.exe   # stars|slow|hold; DETERMINISM_DEMO=check|bench|probe|walk
NNH_SIM_SUBNORMALS=keep build/pc-debug/tests/nnh_tests.exe   # the unit tests with the PC's own float mode (flush, as the 3DS, is the default)
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/probe.nnhs   # spec 038: seven probes (empty twice, a 2 ms load, the ship running and held), then probe/judge: PASS (AC-4)
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/parts.nnhs   # the frame's parts, fill vs draws, the Frame page (Q1 spike on the console)
build/pc-debug/tools/nnh/nnh run models [--pc] --script examples/models/tests/vram.nnhs    # VRAM: the render targets (1996800 with 3D)
build/pc-debug/tools/nnh/nnh run foundation [--pc] --script examples/foundation/tests/news.nnhs   # COUNT_NEW: 1 new per frame, 600 over 600
build/pc-debug/tools/nnh/nnh run rail [--pc] --script examples/rail/tests/check.nnhs   # spec 042: flight lines, a pick, a hit, self-check 394CAD74
build/pc-debug/tools/nnh/nnh run rail [--pc] --script examples/rail/tests/bench.nnhs   # curve, shapes, tweens costs (judged on the console)
RAIL_SHOT=pick NNH_EXIT_AFTER_FRAMES=40 NNH_SCREENSHOT=build/rail.png build/pc-debug/examples/rail/rail.exe   # course|markers|shots|pick; RAIL_DEMO=check|bench
FOUNDATION_DEMO=news NNH_EXIT_AFTER_FRAMES=200 NNH_SCREENSHOT=build/news.png build/pc-debug/examples/foundation/foundation.exe   # meter, parts, new count on screen
ctest --preset pc-debug -L consumer-full                       # spec 032: the consumer project in every way (one engine build each)
tests/consumer_tools/copy_project.sh /e/games/consumer pin     # a copy of it outside the repo, pinned to a local archive of this engine
scripts/check_command_length.sh build/3ds-dev                  # longest 3DS command vs. Windows' 32,767 (limit 50 %)
build/pc-debug/tools/nnh/nnh run reload [--pc] --script examples/reload/tests/check.nnhs   # hot reload: every kind swapped, sums = PC's
build/pc-debug/tools/nnh/nnh run reload [--pc]                 # then save a file in examples/reload/assets/: it reloads (RELOAD_DEMO=bench)
build/pc-debug/tools/nnh/nnh doctor [--pc] [--online]          # tools check: one fix line per problem, exit 0 ready / 1 not
build/pc-debug/tools/nnh/nnh new my-game                       # a game project in ./my-game (outside the repository); then nnh run my-game --pc
ctest --preset pc-debug -L consumer-full -R nnh_new_smoke      # nnh new end to end: local and pinned engine (~4 min)
python -I scripts/docs_tool.py check                           # docs: broken links + the stability page (python3 on Linux)
python -I scripts/docs_tool.py changelog --after 033           # a CHANGELOG draft (printed, never written)
NNH_RELEASE_JOBS=6 sh scripts/release/make_all.sh --ref HEAD --out build/release-snap --snapshot   # every release asset locally
cmake -DVERSION=1.0.0-rc.1 -P scripts/release/set_version.cmake   # the version bump (release commits only)
scripts/check_release_strings.sh build/3ds-release/examples/hello/hello.3dsx  # Release has no debug strings (the .elf keeps DWARF names)
```

Linux checks and libFuzzer run on the homelab build VM `nnhge-build` (VM 120, off by default; the
maintainer allows any session to start/stop it and run builds; `apt`/system changes need an OK):

```sh
ssh homelab 'sudo qm status 101 | grep -q stopped && free -m && sudo qm start 120'   # never with Bazzite (101)
FUZZ="tests/fuzz_remote" scripts/vm_check.sh fast    # incremental sync + unit tests (GCC 13, ASan/UBSan) + 2 min fuzz
FUZZ="tests/fuzz_remote" scripts/vm_check.sh final   # once per spec, before the merge: full ctest, GCC 14, 32-bit, ASan, 10 min fuzz
ssh homelab 'sudo qm shutdown 120'                                                  # when done (it also idles off)
```

A spec's checks run in this order to keep the loops short: implementation complete → one independent review and one
`final` Linux pass together → fixes (re-checked with `fast`) → console runs back to back while the maintainer is there
([docs/tech/cmake.md](docs/tech/cmake.md), "build VM").

- **3DS builds go through `scripts/dkp.sh` on Windows**: devkitPro's toolchain only runs from its MSYS2.
- **GitHub CI is manual** (saves Actions minutes): verify locally before pushing and use the homelab
  build VM for Linux checks; don't trigger or wait for CI runs unless asked. The wiki workflow still
  runs on push to `main` (a few seconds).
- Read the screenshot PNG to verify simulator output without a human.
- Run on a console: Homebrew Launcher → Y, then `nnh run <game>` (builds, finds the console, shows the coloured
  log, saves it in `build/logs/`; [guide](docs/guides/nnh-tool.md)). devkitPro's 3dslink still works:
  `/c/devkitPro/tools/bin/3dslink.exe -s <file>.3dsx -a <ip>`
  (`-s` keeps the PC listening, so logs of Debug/Development builds appear in the terminal).
- Console checks: write a `.nnhs` script and run it with `nnh run <game> --script ...`; the maintainer only presses Y,
  and the verdict, log and screenshots come back to the PC (keep console tests yes/no or fully scripted).
- Platform libraries never call core (no logging there): return errors / set `platform::last_error()`.
- Build budgets: edit one game `.cpp` → simulator < 2 s, `.3dsx` < 5 s; clean engine < 30 s. Measure
  build changes before/after ([docs/tech/cmake.md](docs/tech/cmake.md)).

## Language

Code, comments, docs, skills and agents in **English** (international contributors); talk to the
maintainer in Portuguese.

## Licensing

zlib (`LICENSE`); contributions under the same license. No Nintendo SDK, leaked code or copyrighted
assets. Don't copy code from incompatibly licensed projects; reference them in `docs/REFERENCES.md`.
