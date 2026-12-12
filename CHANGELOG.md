# Changelog

Every change a game developer may notice, per release. The format follows
[Keep a Changelog 1.1.0](https://keepachangelog.com/en/1.1.0/) and the versions
[Semantic Versioning 2.0.0](https://semver.org/) applied to the stable surface of
[docs/api/stability.md](docs/api/stability.md). Each spec's merge adds its lines under "Unreleased"; a release turns
that section into its own (`## [X.Y.Z] - date`), drafted with `python -I scripts/docs_tool.py changelog --after NNN`
and written in a game developer's words ([documentation.md](docs/process/documentation.md#the-changelog)). Sections:
Added, Changed, Deprecated, Removed, Fixed, Security, and Experimental for the parts marked experimental in 1.x.

## [Unreleased]

## [1.0.0-rc.1] - 2026-12-11

Everything the engine has is listed below. The final 1.0 will hold the same, plus the fixes found while checking
this candidate and a first game made with it.

### Added

- Games are scenes on a stack (`push`, `pop`, `replace`, `nnh::run()`) that talk through an event bus delivered once per
  frame ([scene.md](docs/api/scene.md), [events.md](docs/api/events.md); spec [001](specs/001-event-bus-and-scenes/spec.md)).
- The foundation: frame time and a fixed step, leveled logs per channel, asserts and a crash screen, `nnh::Result`,
  tagged memory with budgets, file access confined to the game's folder with atomic saves, capability queries, a
  profiler and a debug overlay ([fs.md](docs/api/fs.md), [log.md](docs/api/log.md); spec
  [002](specs/002-core-foundation/spec.md)).
- Buttons, Circle Pad, C-Stick, ZL/ZR and touch, with the PC's keyboard, mouse and gamepad standing in for them
  ([input.md](docs/api/input.md); spec [003](specs/003-full-input/spec.md)).
- 2D drawing: textures, sprites with rotation, scale and flips, shapes, 16 layers and a 2D camera on both screens
  ([gfx.md](docs/api/gfx.md); spec [004](specs/004-2d-graphics/spec.md)).
- Text with the built-in NNHGE font, the same pixels on every system ([text.md](docs/api/text.md); spec
  [005](specs/005-text-and-builtin-font/spec.md)).
- The PC simulator's window: layouts of the two screens, scale, fullscreen, remembered settings
  ([simulator.md](docs/api/simulator.md); spec [006](specs/006-simulator-window/spec.md)).
- An assets folder packed with the game (romfs on the 3DS, a folder on the PC), read by path
  ([assets.md](docs/api/assets.md); spec [007](specs/007-assets-and-romfs/spec.md)).
- Sound effects and streamed music (WAV, Ogg Vorbis) with loop points, fades, crossfades and mixer groups
  ([audio.md](docs/api/audio.md); spec [008](specs/008-audio/spec.md)).
- A game's HOME Menu icon, title and banner, and an installable `.cia` ([packaging.md](docs/guides/packaging.md); spec
  [009](specs/009-packaging/spec.md)).
- The `nnh` command: build, send the game to the console, show and save its coloured log, install a `.cia`
  ([nnh-tool.md](docs/guides/nnh-tool.md); spec [010](specs/010-nnh-cli-run/spec.md)).
- NNH Link: build and run games from the console, the PC compiling them (`nnh serve`)
  ([nnh-link.md](docs/guides/nnh-link.md); spec [011](specs/011-nnh-link/spec.md)).
- Tiled maps converted at build time, tile layers with parallax, objects and properties, and moving boxes through solid
  and one-way tiles ([tilemap.md](docs/api/tilemap.md), [collision.md](docs/api/collision.md); spec
  [012](specs/012-tilemaps-and-collision/spec.md)).
- Test scripts (`.nnhs`) that press buttons, touch, take screenshots and check the log of a running game, on the
  console or in the simulator ([testing-on-the-console.md](docs/guides/testing-on-the-console.md); spec
  [013](specs/013-console-remote/spec.md)).
- Data assets: typed game data in hand-written files, checked by the build ([data.md](docs/api/data.md); spec
  [014](specs/014-data-assets/spec.md)).
- Tweens with 19 easings, sequences and timers on the frame clock ([tween.md](docs/api/tween.md); spec
  [015](specs/015-tweens-and-timers/spec.md)).
- Sprite animation with clips, markers and a small state machine, from code or Aseprite exports
  ([animation.md](docs/api/animation.md); spec [016](specs/016-sprite-animation/spec.md)).
- Input actions with several bindings each, contexts that follow scenes, remapping and saved bindings
  ([actions.md](docs/api/actions.md); spec [017](specs/017-input-actions/spec.md)).
- A camera rig that follows a target with a dead zone, smoothing, limits, shake and zoom
  ([camera.md](docs/api/camera.md); spec [018](specs/018-camera-helpers/spec.md)).
- Collision layers and queries: raycasts, line of sight, box casts and overlaps on grids and the game's own boxes
  ([collision.md](docs/api/collision.md); spec [019](specs/019-collision-layers-and-queries/spec.md)).
- Object pools with generational handles, and a world of entities with components and tags
  ([pool.md](docs/api/pool.md), [entities.md](docs/api/entities.md); spec [020](specs/020-entities/spec.md)).
- Prefabs: named entity templates with variants, spawned from code or Tiled objects
  ([prefabs.md](docs/api/prefabs.md); spec [021](specs/021-prefabs/spec.md)).
- 2D transforms and parent and child entities ([transform.md](docs/api/transform.md),
  [hierarchy.md](docs/api/hierarchy.md); spec [022](specs/022-scene-tree-and-transforms/spec.md)).
- Scene transitions: fades, wipes, irises and your own effects around a scene change
  ([transition.md](docs/api/transition.md); spec [023](specs/023-scene-transitions/spec.md)).
- Particle emitters with bursts, shapes, gravity and colour and size over life, the same on PC and 3DS
  ([particles.md](docs/api/particles.md); spec [024](specs/024-particles/spec.md)).
- Pathfinding on grids: A* searches, smoothed paths, distance fields and a path follower
  ([pathfinding.md](docs/api/pathfinding.md); spec [025](specs/025-grid-pathfinding/spec.md)).
- Save data with versions: save structs with field ids, migration steps and a backup on damage
  ([saves.md](docs/api/saves.md); spec [027](specs/027-save-versions/spec.md)).
- UI widgets: menus, options, lists, dialogs and HUDs driven by buttons and touch ([ui.md](docs/api/ui.md),
  [menus.md](docs/guides/menus.md); spec [028](specs/028-ui-widgets/spec.md)).
- The game's own fonts and translated strings with plural forms and a language switch
  ([fonts.md](docs/api/fonts.md), [localization.md](docs/api/localization.md); spec
  [029](specs/029-game-fonts-and-localization/spec.md)).
- Game projects outside the engine repository, the engine pinned by URL and SHA-256
  ([game-projects.md](docs/guides/game-projects.md); spec [032](specs/032-game-projects/spec.md)).
- `nnh new` writes a game project, `nnh doctor` checks the tools, `nnh --version`
  ([your-first-game.md](docs/guides/your-first-game.md); spec [033](specs/033-nnh-new-and-doctor/spec.md)).
- The engine's version in C++ (`<nnh/version.hpp>`: `NNH_VERSION`, `NNH_VERSION_OF`, `nnh::version()`,
  `nnh::version_at_least()`) and CMake (`NNHGE_VERSION_LABEL`, `NNHGE_VERSION_STRING`), and a log line at start naming
  it in Debug and Development builds ([version.md](docs/api/version.md); spec
  [034](specs/034-versions-and-releases/spec.md)).
- `NNH_DEPRECATED("message")` marks an engine function, type, enumerator or variable as deprecated: every use warns with
  what to use instead; deprecated `nnh_add_game()` keywords print a CMake deprecation warning and still work
  ([version.md](docs/api/version.md#deprecating-an-api)).
- The 1.x promise: what stays stable, what is experimental, what may change ([stability.md](docs/api/stability.md)).
- Part of a text drawn with the layout of the whole text: `TextOptions::first_line` and `line_count` (a window of
  wrapped lines, without an ellipsis), `max_chars` (only the first characters, each where the whole text puts it; spaces
  dropped at a wrap count), `gfx::measure_lines` (a record per wrapped line), and `Ui::set_reveal_chars` for labels in
  the same unit: typewriters and pages where no word moves ([text.md](docs/api/text.md#drawing-part-of-a-text); spec
  [036](specs/036-dialogue-and-cutscenes/spec.md)).

### Changed

- A data type over 16 KiB is now refused by the build's schema step, with its size, the limit and its three largest
  members, instead of a compile error without numbers; `data.md` lists the size of every field kind
  ([data.md](docs/api/data.md#sizes); spec [042](specs/042-3d-motion-and-collision/spec.md)).
- `nnh::mem::region_stats(MemRegion::Vram)` now includes the render targets the engine holds in video memory (under the
  engine tag `targets`): on the console it read 0 before; the simulator reports the console's numbers
  ([memory.md](docs/api/memory.md#what-each-region-s-stats-count); spec [038](specs/038-measuring-a-frame/spec.md)).
- The debug overlay's SELECT + R cycle is Stats → Frame → Tunables → Watches (the Frame page is new): the Tunables page
  is two presses away ([debug.md](docs/api/debug.md); spec [038](specs/038-measuring-a-frame/spec.md)).
- The PC simulator warns, in Debug and Development builds, the first time a frame of the game computes or reads a float
  too small to be normal ("subnormal", below about 1.2e-38): the 3DS treats such floats as zero, so the result may
  differ on the console ([simulator.md](docs/api/simulator.md#subnormal-floats), [determinism](docs/guides/determinism.md);
  spec [037](specs/037-deterministic-logic-kit/spec.md)).
- The PC simulator now treats subnormal floats as zero by default, as the 3DS does, in every preset (and so does the
  engine's own test runner): a game's checksum lines on the PC give the console's bits without asking.
  `NNH_SIM_SUBNORMALS=keep` keeps them for a run; host tests that state a PC fact use
  `nnh::floats::FlushScope{false}` ([floats.md](docs/api/floats.md#the-simulators-mode); spec
  [037](specs/037-deterministic-logic-kit/spec.md)).

### Fixed

- 3DS: `PathMap::sync` had become about 25 % slower on the Old 3DS (3.84 → 4.87 ms in the pathfinding bench) only because
  other code moved it in memory; its two hot functions are now aligned to a cache line (3.86 ms).
- 3DS: streamed music read its file through newlib's small buffer, about four times slower than needed (Old 3DS: a
  WAV stream's reads fell from 12.8 to 3.2 ms a frame). The audio bench now shows where streaming's time goes.
- Streamed music no longer spends whole frames at once: a WAV track reads each buffer in one read, an Ogg track decodes
  a frame's worth of audio each frame instead of a whole buffer every ~8 frames, its loop point no longer reads page
  headers one by one (found when the track starts), and a loop to the start no longer parses the file's headers again
  ([audio.md](docs/api/audio.md#music), D74). A loop seek's decoding is spread over frames too, and `play()` decodes
  three buffers instead of four. Old 3DS: an Ogg 32 kHz track's worst frame fell from ~107 to ~15 ms and its loop seek
  from 65–75 to 0.01 ms; reading the card (6–10 ms a call) is what is left, for a later read-ahead step.
- 3DS: a streamed music track's file is now read ahead by a thread, 32 KB at a time, so the frames that played it no
  longer wait 6–10 ms on each read of the card; looping tracks read ahead across their loop. It costs 64 KB of the
  `audio` memory per playing track ([audio.md](docs/api/audio.md#music), D75). Old 3DS XL: no streamed case loses a
  frame any more (before: up to 7 slots lost per ~600 frames); a streamed WAV's worst frame fell from 11.5 to 0.94 ms,
  an Ogg 16 kHz track's from 11.3 to 2.81 ms, and an Ogg 32 kHz track's from 15.4 to 7.8 ms (its decoding).
- `load_sound` of an Ogg Vorbis file larger than 16 KB read its file bytes through a pointer that was no longer valid
  while decoding (it usually worked by luck); found by AddressSanitizer with spec 035's tests.
- 3DS: after a 3D pass whose last draw was an opaque or cut-out material, the 2D drawn later on both screens (text,
  sprites with transparent pixels) lost its transparency for as long as 3D passes kept ending that way: text showed as
  solid blocks. The 3D pass now restores citro2d's blending ([devkitpro-3ds.md](docs/tech/devkitpro-3ds.md)).
- 3DS: a mesh without vertex colours (a glTF model without `COLOR_0`, `make_sphere`, `create_mesh` without `.colors`),
  or one drawn with `vertex_colors = false`, drawn after a mesh with both texture coordinates and vertex colours in the same 3D pass was dark and blotchy instead
  of drawn as white × its material. The 3D pass now sends the fixed white (and the fixed texture coordinates, which
  went to the wrong attribute for meshes with colours and no texture coordinates) whenever the vertex format changes
  ([devkitpro-3ds.md](docs/tech/devkitpro-3ds.md)).
- 3DS: a mesh with vertex colours drawn with `vertex_colors = false` (and no texture coordinates) was not drawn at all.
  The 3D pass now names the vertex bytes it skips as padding ([devkitpro-3ds.md](docs/tech/devkitpro-3ds.md)).
- `nnh run --script`: a script that failed on a message the game refused or got late (`the console rejected the
  message (frame out of order)`, `... (late)`) while later input was already on its way left `nnh` waiting and the game
  running (the simulator held its `.exe`, so the next build couldn't link). `nnh` ends with exit 1 and the game closes,
  as after any FAIL: games built from now on quit as soon as the closing `Bye` arrives (also out of order or after 8
  bad messages in a row), dropping the input still queued; for games built with an older engine the `Bye` is sent
  behind that input and `nnh` waits until it has played (at most 60 s). An interactive `end` typed during a long
  `hold` no longer swallows the next command ([testing-on-the-console.md](docs/guides/testing-on-the-console.md)).

### Experimental

- Music: `music::Options::preload` reads a track's whole file when it starts, so nothing is read while it plays (its
  size on the heap until it ends; [audio.md](docs/api/audio.md#music), D74).
- Music: `music::stream_stats()` and `reset_stream_stats()` count what streaming an Ogg track did each frame (buffers
  finished whole because the queue was low, the fewest frames queued, the most decoded in a frame) and, on the 3DS,
  the reads the read-ahead served, waited for or missed (D75), for benches; `music::set_read_ahead_check()` (Debug and
  Development) compares each of those reads with the file.
- 3D: meshes from code or glTF, materials, lights and a 3D camera on the top screen, mono and stereo
  ([mesh.md](docs/api/mesh.md), [gfx3d.md](docs/api/gfx3d.md); spec [026](specs/026-3d-foundation/spec.md)). The 3D
  maths (`<nnh/math3d.hpp>`) is stable. Probe pixels (`gfx3d::request_probes`) can read the bottom screen too.
- 3D presentation: camera-facing billboards (`gfx3d::reserve_billboards`, `draw_billboard`: screen- or axis-facing,
  sized in world units or screen pixels, one submission for a run of the same material), `make_quad` and
  `gfx3d::facing_rotation`, additive blending (`AlphaMode::Add`), draws over everything (`DrawGroup3D::Overlay`) and
  at infinity (`DrawGroup3D::Background`: a sky of any size, never cut by the far plane), fades near the camera and by
  distance (`DrawOptions3D::near_fade`, `fade_start`, `fade_end`), `Stats3D::submissions` and `max_billboards`
  ([gfx3d.md](docs/api/gfx3d.md#presentation), guide [models](docs/guides/models.md#presentation-patterns); spec
  [040](specs/040-3d-presentation/spec.md) part A; console checks passed). A `.nnhmesh` material may now hold alpha
  mode 3 (`Add`).
- 3D fog and saturation: a screen's linear fog towards a colour by view depth (`Fog3D`, `gfx3d::set_fog`, `fog`;
  `Material3D::fog = false` opts a material out, background draws are never fogged, opaque draws stay opaque) and a
  screen's saturation with a per-draw override (`gfx3d::set_saturation`, `saturation`, `DrawOptions3D::saturation`:
  "the world grey, the ship in colour") ([gfx3d.md](docs/api/gfx3d.md#fog-and-saturation); spec
  [040](specs/040-3d-presentation/spec.md) part B; console checks passed).
- Stereo comfort and 2D at a depth: the numbers of stereo (`gfx3d::parallax`, `depth_at_parallax`, `view_depth`,
  `pixels_per_unit`, `visible_size`, `set_stereo_intent`, `comfort_depth`), comfort limits the engine keeps
  (`StereoSettings::max_pop_out`, `max_behind`, `comfort_fade`), a top layer at a view depth (`gfx3d::set_layer_depth`),
  a Debug/Development readout with HUD zones (`gfx3d::stereo_readout`, `set_hud_zones`), and 2D layers and draws at a
  parallax in the new `<nnh/stereo.hpp>` (`set_layer_parallax`, `ParallaxScope`, `eye_shift`)
  ([stereo.md](docs/api/stereo.md), [gfx3d.md](docs/api/gfx3d.md#comfort), guide
  [models](docs/guides/models.md#comfortable-stereo); spec [041](specs/041-stereo-comfort/spec.md) part A; console
  checks passed). Stable from this release: `screenshot NAME anaglyph` in `.nnhs` scripts (an anaglyph and a
  side-by-side pair of the top screen) and `nnh run --pc --eye left|right|anaglyph`.
- Cheap static 2D: a text cache (`<nnh/text_cache.hpp>`: `TextCache`, `CachedText`) that keeps a piece of text as
  coverage in pages it made once and draws it as one quad per line, with the pixels `draw_text` gives (any colour at
  the draw, pages of a wrapped text, languages and hot-reloaded fonts followed, glyphs when full), and textures made
  and changed in code (`<nnh/texture_pixels.hpp>`: `create_texture`, `update_texture`, `texture_pixel_stats`)
  ([text-cache.md](docs/api/text-cache.md), [texture-pixels.md](docs/api/texture-pixels.md); spec
  [039](specs/039-cached-text-and-dynamic-textures/spec.md) part A; console checks passed). Stable from this release:
  `expect-same-picture NAME_A NAME_B` in `.nnhs` scripts (two different screenshots, each taken once). `nnh::mem` counts 47 tags apart (was 31).
- Measuring a frame: the engine's frame meter and its 60 Hz verdict (`profile::FrameMeter`: frames rounded to whole
  display slots, slots lost, late frames, stalls; "measured only" in the simulator and in Debug builds), the headroom
  probe (`profile::headroom_start`, `busy`), the frame's parts with the GPU's share where the system measures it
  (`profile::frame_parts`, `can_measure_gpu`), a profile scope by name (`profile::scope`), the `operator new` count
  (`nnh_add_game(... COUNT_NEW)` or `profile::note_new()`; `new_calls_last_frame`, `new_calls`), the VRAM the platform
  holds (`mem::region_reserved`, `engine_targets_tag`), the overlay's Frame page, and a report of each converted model's
  numbers in the build folder (`nnh-assetc mesh --report`) ([profile.md](docs/api/profile.md),
  [memory.md](docs/api/memory.md); spec [038](specs/038-measuring-a-frame/spec.md) part A; console checks passed).
  Stable from this release: the `.nnhs` line `headroom [window N] [grid MS] [strict] [expect >= MS] [within N]`, the
  typed `headroom` command of `nnh run`, and the `nnh_add_game()` keyword `COUNT_NEW`.
- 3D motion and collision: curves through the game's points moved along by distance with a tested accuracy (`Curve3`:
  positions, tangents, a frame, the nearest point; `CurveCursor` with a speed profile and Stop/Loop/Bounce ends), tests
  between spheres, boxes, planes, rays, segments and moving spheres with spec 019's layer bits over the game's own
  spheres (`<nnh/collision3d.hpp>`; `Sphere` and `Aabb3` moved there from `<nnh/mesh.hpp>`, which includes it),
  `Vec3` and `Quat` tweens, and `nnh::Vec3` fields and `data::MeshRef` model references in data assets
  ([curve.md](docs/api/curve.md), [collision3d.md](docs/api/collision3d.md), [tween.md](docs/api/tween.md#3d-values),
  [data.md](docs/api/data.md); spec [042](specs/042-3d-motion-and-collision/spec.md) part A; console checks passed).
  Stable from this release: the written forms `at = [x, y, z]` and `model = "models/drone"` in data files.
- Live values: tunables and watches on the debug overlay and through `nnh run` ([live.md](docs/api/live.md); spec
  [030](specs/030-live-values/spec.md)).
- Hot reload of assets under `nnh run`, and the queries that tell a game what was reloaded
  ([assets.md](docs/api/assets.md#hot-reload); spec [031](specs/031-hot-reload-assets/spec.md)).
- A deterministic game-logic kit: seeded random numbers and a stateless hash (`<nnh/random.hpp>`), a checksum of game
  state printed like the examples' sums (`<nnh/checksum.hpp>`), `approach` and `smooth` that land on their target
  (`<nnh/smooth.hpp>`), step clocks for slow motion and hit-stop with blended drawing (`<nnh/step_clock.hpp>`), their 3D
  forms (`<nnh/logic3d.hpp>`), and the console's float mode for host tests with a count of the frames that met a
  subnormal (`<nnh/floats.hpp>`): the same results on the PC and the 3DS ([random.md](docs/api/random.md),
  [checksum.md](docs/api/checksum.md), [smooth.md](docs/api/smooth.md), [step-clock.md](docs/api/step-clock.md),
  [logic3d.md](docs/api/logic3d.md), [floats.md](docs/api/floats.md); guide
  [determinism](docs/guides/determinism.md); spec [037](specs/037-deterministic-logic-kit/spec.md)).
- Audio for speech and mixing: an `Interface` group (`kAudioGroupCount` is now 4), ducks that lower a group apart from
  the player's volumes (by call, or by rule while another group sounds, with attack, hold and release in whole
  frames), voice fades that run during scene transitions, a voice's position, `SoundChannel` (one voice at a time, a
  new line replacing the old quietly), music from memory with the streamed music's loop points and crossfades, and a
  sound's length and size without loading it (`audio::sound_info`, also over bytes in host tests); `LimitReached` now
  names the size and `kMaxSoundBytes` ([audio.md](docs/api/audio.md); spec
  [035](specs/035-audio-speech-and-mixing/spec.md)).
- Dialogue lines and cutscenes (`<nnh/dialogue.hpp>`): a queue of lines that lasts as long as each line's voice clip
  or its length, reveals it letter by letter, plays its voice and can be cut, advanced and paused, with events and the
  same frames with or without sound; a cinematic mode with letterbox bars, the game's controls blocked and advance and
  skip buttons; a ready subtitle that draws a line as pages ([dialogue.md](docs/api/dialogue.md); guide
  [dialogue and cutscenes](docs/guides/dialogue-and-cutscenes.md); spec [036](specs/036-dialogue-and-cutscenes/spec.md)).
