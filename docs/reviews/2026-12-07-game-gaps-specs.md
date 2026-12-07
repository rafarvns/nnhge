# Analysis of the draft specs 035 to 042 (2026-12-07)

Status: review for the maintainer. The eight specs stay `draft`; nothing here approves or decides anything.

Scope: every spec added on the branch `specs/game-gaps-2026-12-07` since `main`
([035](../../specs/035-audio-speech-and-mixing/spec.md), [036](../../specs/036-dialogue-and-cutscenes/spec.md),
[037](../../specs/037-deterministic-logic-kit/spec.md), [038](../../specs/038-measuring-a-frame/spec.md),
[039](../../specs/039-cached-text-and-dynamic-textures/spec.md), [040](../../specs/040-3d-presentation/spec.md),
[041](../../specs/041-stereo-comfort/spec.md), [042](../../specs/042-3d-motion-and-collision/spec.md)), written from
the [game-gaps study](../plans/2026-12-07-game-gaps.md). No plan or tasks exist yet, so the "every FR has a task"
half of the checklist does not apply.

Method: the "analyze" mode of the `nnh-review` skill and the quality checklist of the `nnh-spec` skill. Each spec
was read whole, and each claim about the engine was checked against the public headers, the API pages and
[stability.md](../api/stability.md) on this branch, not against the study. Checked per spec: every FR testable and
covered by an AC; constitution conflicts; overlap between the eight and with existing specs and APIs; PC and 3DS
both covered; open questions listed, not decided; the stability class stated; names consistent across specs.

Severity, as the skill defines it: **blocker** (breaks a constitution article or a build or test), **should fix**,
**nit**.

## Result in short

- **No blocker.** No spec breaks a constitution article as written, each one cites the articles that apply, each
  has console and simulator acceptance criteria, and each states a stability class.
- **All 131 functional requirements are named by an acceptance criterion** (035: 16, 036: 17, 037: 17, 038: 16,
  039: 16, 040: 16, 041: 17, 042: 16). The gaps are inside requirements: clauses of an FR that no AC observes.
  They are listed per spec below.
- **Three contradictions with what the engine already does**: spec 035's fades against spec 030's pause (audio
  holds), spec 038's verdict against the rule `examples/platformer` uses today, and "angles in turns" in specs 037
  and 042 against an engine that uses radians everywhere.
- **Four overlaps with existing API** that the specs did not name: `AudioGroup::Dialogue` and the type `nnh::Voice`
  (035), `measure_text` and `TextCaret::line` (036), `PathFollower` of spec 025 (042), and the test framework's
  `operator new` counter (038).
- **One gap in the stability rules** that four specs lean on: the stability page has an experimental class for
  parts of headers only. New `nnh_add_game()` keywords, `.nnhs` commands, `nnh` options and source-file kinds are
  stable from the release that ships them.

| Spec | Blocker | Should fix | Nit |
|------|---------|------------|-----|
| Across specs | 0 | 6 | 2 |
| 035 Audio for speech and mixing | 0 | 5 | 2 |
| 036 Dialogue and cutscenes | 0 | 4 | 5 |
| 037 Deterministic logic kit | 0 | 3 | 3 |
| 038 Measuring a frame | 0 | 3 | 3 |
| 039 Cached text, dynamic textures | 0 | 3 | 3 |
| 040 3D presentation | 0 | 2 | 3 |
| 041 Stereo comfort | 0 | 4 | 1 |
| 042 3D motion and collision | 0 | 2 | 4 |

## Findings across specs

**X-1 (should fix) Tool-surface additions have no experimental class.** Constitution XII;
[stability.md](../api/stability.md), "Stable in 1.x" items 2, 3 and 5 and "Experimental in 1.x". The page marks
*parts of headers* as experimental. `nnh_add_game()` keywords, the source input formats, `nnh` options and `.nnhs`
commands are stable once a release has them. Spec 035's constraint XII calls its new keywords "born experimental";
spec 042's calls its new data field kinds "born experimental"; specs 038 and 041 call their `.nnhs` and `nnh`
additions "additive" and name no class; spec 037's Q6 proposes a script command. Fix: each spec says that these
parts are stable from their first release unless the stability page gains a class for them, and asks the
maintainer which (an open question, not a decision).

**X-2 (should fix) Debug-only API must still compile in Release.** Spec 030's pattern (`docs/api/live.md`: "in
Release every call is an empty inline"). Spec 041 FR-17 says its readout "does not exist" in Release; spec 038
FR-4 and FR-7 say "in Debug and Development" and nothing about Release; spec 037 FR-15 says "nothing in Release".
A game that calls these must build in all six presets. Fix: say "every call compiles in Release and does nothing
(reads zero)", and in 038 ask whether the frame meter itself measures in Release.

**X-3 (should fix) Three specs add to `Stats3D` with three vocabularies.** `engine/core/include/nnh/gfx3d.hpp:94`
has `draws`, `culled`, `triangles[2]`. Spec 038 FR-10 adds "submeshes submitted", spec 040 FR-5 "submissions" (a
batch of billboards is one), spec 041 FR-12 the parallax extremes. A mesh of four submeshes is 1 draw and 4 of
what 038 counts; 16 batched billboards are 16 draws and 1 of what 040 counts: the same quantity (what the GPU
receives) under two names. Fix: both specs name one quantity, "submissions: what the GPU receives, one per drawn
submesh and one per billboard batch", and leave the field's name to the plan.

**X-4 (should fix) One rule for measured costs.** Spec 038 FR-16 requires every cost in the docs to name a bench
case and a date. Specs 035 (AC-13), 039 (AC-10, AC-11), 040 (FR-16, AC-10, AC-11), 041 (AC-9) and 042 (AC-11) add
measured costs to the docs without that rule, and 039 AC-10 uses 038's probe while 038 is absent from its header.
Fix: each of them cites the rule ("a named bench case of the example, runnable with one `nnh run --script` line"),
which holds whether or not spec 038 exists by then.

**X-5 (should fix) "Angles in turns" against radians.** `nnh/transform.hpp:24`, `nnh/math3d.hpp:6`,
`nnh/particles.hpp:101`: every angle in the engine is in radians (`kQuarterTurn` is `float(π/2)`). Spec 037 FR-5
defines `approach` and `smooth` "for angles in turns"; spec 042 Q7 offers "three angles in turns" for data files.
Fix: radians in 037 FR-5; in 042 Q7 name the engine's unit and leave the file's unit as the question it is.

**X-6 (should fix) Requirements that state one answer of an open question without pointing at it.** `nnh-spec`:
"open questions are listed, not silently decided". The questions exist, but the FR reads as settled: 036 FR-5
(Q3), FR-13 (Q6); 038 FR-4 (Q3), FR-8 (Q1), FR-9 (Q7), FR-11 (Q6), FR-13 (Q5); 039 FR-2 (Q2, Q3), FR-10 (Q4, Q9);
040 FR-2 (Q1), FR-5 (Q2), FR-6 (Q6), FR-7 (Q8), FR-8 (Q3), FR-11 (Q5), FR-12 (Q7); 041 FR-5 (Q2), FR-8 (Q3),
FR-13 (Q5), FR-15 (Q7); 042 FR-1 (Q2), FR-3 (Q4), FR-9 (Q6). Fix: add the pointer to each.

**X-7 (nit) The eight are not as independent as the study says.** The study: "S2 needs S1, the others are
independent". Spec 041's comfort limit (FR-9) is kept by spec 040's near fade if 041 Q1 is answered as
recommended, and that waits for 040 Q4; spec 039 AC-10 prefers spec 038's probe; specs 035, 039, 040, 041 and 042
write into the "Costs" sections spec 038 defines. Fix: say so in the headers of 039 and 041 and in the study's
sentence.

**X-8 (nit) Two answers to one need: a marker on a 3D target.** Both 040 and 041 cite FB-016. Spec 040 answers
with a billboard drawn over everything (FR-2, FR-7: in the 3D pass, perspective or pixel size, 3D budget); spec
041 with a 2D draw at a depth (FR-6: in a 2D layer, pixel-sharp, 2D budget). They do not conflict, but neither
says when to use which, and both promise a "reticle" pattern in a guide. Fix: a cross-note in each and an open
question in 041 (both, or one).

## Spec 035: Audio for speech and mixing

**035-1 (should fix) Fades during the debug pause contradict spec 030.** `docs/api/live.md:87`: while paused "audio
holds". FR-4 says the engine advances fades "while the debug pause holds the game" and AC-3 tests that the fade
"still ends" under the pause; the same FR says "a paused voice's fade waits with it". Both cannot hold. Fix: fades
and ducks hold with the audio under spec 030's pause; AC-3 checks that; a new open question lets the maintainer
choose the other way (which would change spec 030).

**035-2 (should fix) The groups: `Dialogue` exists, `Voice` is taken.** `nnh/audio.hpp:20`:
`enum class AudioGroup { Effects, Music, Dialogue }` and `kAudioGroupCount = 3`; `nnh/audio.hpp:55`: `struct
Voice` is a playing instance. FR-5 asks for "at least two" more groups to separate interface sounds, speech and
effects, but speech already has `Dialogue`: the evidence (the game put its menu sounds in `Dialogue`) asks for
one, an interface group. Q1 recommends the names `Voice` and `Interface`: `AudioGroup::Voice` beside `nnh::Voice`
would be confusing, and it would duplicate `Dialogue`. A new group also changes the value of the public constant
`kAudioGroupCount`. Fix: FR-5 names today's three and asks for at least an interface group; Q1 states the
collision and the constant.

**035-3 (nit) "Channel" means two things.** FR-6's one-at-a-time channel, and the channel count of a file (FR-9,
FR-13, FR-14). Fix: one sentence in FR-6; the type's name is the plan's.

**035-4 (should fix) AC-11 contradicts FR-6.** "Three queued voice lines on a channel": a channel has no queue (a
new clip replaces the one sounding), and the queue is spec 036's by this spec's own non-goals. Fix: the example
plays three lines one after the other itself.

**035-5 (should fix) Music from memory under hot reload is undefined.** `docs/api/assets.md:151`: a reloaded
`Sound` stops its voices (each with `SoundFinished`); reloaded streamed music "goes on at the same sample". FR-8
plays a `Sound` as music: which rule applies? Fix: an open question (the spec should not pick silently).

**035-6 (nit) FR-16 is not a requirement of its own.** It restates FR-9 and an open question. Fix: reword it as
the observable need (no hand-kept table: a host test and a data-driven line both get a clip's length).

**035-7 (should fix) Clauses no AC observes.** FR-6 (the short fade on a replace, pause on a channel); FR-11
(clamping, the assert for a negative or non-finite time); FR-14 (the printed line, the report for a file over the
declared rate); FR-15 (only the example checks it; nothing on the fake platform); constraint X asks for the
converter to be fuzz-tested and AC-9 has no fuzz run (`tests/fuzz/libfuzzer_wav.cpp` and `libfuzzer_ogg.cpp` exist
for the readers). Fix: extend AC-5, AC-8, AC-9 and AC-10.

Also here: X-1 (the new `nnh_add_game()` keywords), X-4 (AC-13).

## Spec 036: Dialogue lines and cutscene presentation

**036-1 (should fix) FR-9's queries overlap existing API.** `nnh/gfx.hpp:206`: `TextCaret::line` gives the line of
every character through `measure_chars`; `measure_text(utf8, options)` gives the wrapped height, so the line
count. FR-9 asks for "a query [that] answers how many lines a text wraps into and which line holds a given
character" as if neither existed. Fix: FR-9 names them and leaves "a cheaper direct query" to the plan.

**036-2 (should fix) The cinematic mode and scenes.** FR-16 says "ending the scene that began the mode ends it
(D30)", but no requirement says the mode is bound to a scene, and D30 attachments are values a scene owns. AC-6
tests neither that nor the mode's two events. Fix: FR-16 states the binding as optional like the queue's (FR-7);
AC-6 covers the scene exit and the events.

**036-3 (should fix) The voice under the debug pause.** FR-7: the queue "does not advance while the engine's debug
pause holds the game", and FR-3 times lines by the clip's length, not by the audio output. If the voice kept
playing through the pause, the subtitle and the voice would part. With 035-1 fixed the audio holds too. Fix: say so
in FR-7.

**036-4 (should fix) Clauses no AC observes.** FR-1 (a text by key resolved when shown; two queues at once); FR-3
(an explicit duration wins; the same frames with the audio output off); FR-7 (the scene binding); FR-9 (the
`max_lines` rule inside a window); FR-17 (the queue alone links no drawing code). Fix: extend AC-1, AC-3, AC-5 and
AC-7.

**036-5 (nit) Events with several queues.** FR-1 allows several queues; FR-8's events carry a line id only. A
subscriber cannot tell the radio's line 3 from the tutorial's. Fix: the events also carry a game-chosen queue id.

**036-6 (nit) The reveal count's unit.** FR-4 counts code points; FR-11 drives the UI label's reveal from it
(`set_reveal(w, n)`, `revealed`, `text_cells` in `docs/api/ui.md`). The two counts must be one unit. Fix: FR-11
says so.

**036-7 (nit) Article III is not cited.** FR-9 and FR-10 add members to `TextOptions` in `<nnh/gfx.hpp>`, the
light header every game includes. Fix: add the line.

**036-8 (nit) The bars in stereo.** Opaque bars at screen depth over things that stand in front of the screen are
the discomfort spec 041 is about. Fix: add it to Q6.

**036-9 (nit) Advance and skip: buttons or actions?** FR-14 says "two controls, configurable", the header says the
spec works with spec 017, and `input::set_blocked` also stops action events (`nnh/input.hpp:124`). Whether a
control may be an input action is unsaid. Fix: an open question.

Also here: the line range of FR-9 and spec 039 FR-9 should be spelled once (fixed in both).

## Spec 037: Deterministic game-logic kit

**037-1 (should fix) Angles in turns.** X-5.

**037-2 (should fix) 3D types in a kit for every game.** Constitution III and XI. FR-5 (`Vec3`), FR-7 (`Vec3`,
`Quat`) and FR-11 (`Vec3`, `Quat`, the transforms of specs 022 and 026) put 3D math into helpers a 2D game will
include; constraint III only promises "no new include in existing public headers". Spec 042 FR-12 states the rule
for tweens ("a game that tweens neither type does not get the 3D math header pulled in"). Fix: the same sentence
here, with a compile check in AC-5.

**037-3 (should fix) Clauses no AC observes.** FR-2 (golden values of the hash); FR-6 (the same bits with the
flush mode on and off); FR-8 (the printed format); FR-9 (a rate change applies from the next frame; the cap above
rate 1); FR-15 (nothing in Release). Fix: extend AC-1, AC-3, AC-4, AC-5 and AC-7.

**037-4 (nit) The `Quat` blend.** FR-11 does not say which way round; spec 042 FR-12 says "the short way, the
result normalised", and `nlerp` and `slerp` exist (`nnh/math3d.hpp:112`). Fix: one rule, named in both.

**037-5 (nit) Step clocks and the debug pause.** "Step" is also spec 030's frame step. A clock is asked by the
game's update, so it takes no step while the pause holds and one when a frame is stepped. Fix: say it in FR-9.

**037-6 (nit) FR-14 on the console.** Unsaid what the call does where subnormals are always flushed. Fix: "it
changes nothing there".

Also here: X-1 (Q6's script command), X-2 (FR-15).

## Spec 038: Measuring a frame

**038-1 (should fix) The verdict against today's rule.** `examples/platformer/frame_meter.hpp:3`,
`door_run.cpp:41`: today a frame over 25 ms missed its slot, the verdict is judged in **Development** builds on
the console *and* on the PC (`pc-dev`), and a Debug build prints "not judged (Debug)". FR-2 judges by system (the
simulator is "measured only") and says nothing of the build flavour; AC-2 promises that the platformer's scripts
"print the same verdict lines as before", which a new rule (Q2) and a new simulator default (Q10) cannot give.
Fix: FR-2 names today's rule and its two axes; AC-2 promises the same PASS or FAIL on the console, not the same
text; Q10 asks about the flavour too.

**038-2 (should fix) Release.** X-2: FR-4 and FR-7 say nothing of Release, and whether the meter (FR-1) measures in
a Release build is unsaid while the header says "nothing in Release". Fix: a requirement that every call compiles
in Release, and an open question for the meter.

**038-3 (should fix) Clauses no AC observes.** FR-2 (the strict mode); FR-5 (a probe on a held frame with a part
`set` off); FR-6 (the typed command; a failing `expect`); FR-7 (the load spends what it is asked); FR-8 (a part the
simulator cannot measure reads 0 with the capability false); FR-14 (both vertex counts). Fix: extend AC-1, AC-3,
AC-4, AC-5 and AC-9.

**038-4 (nit) FR-12 and the test framework.** `tests/framework/alloc_counter.cpp:53` already replaces the global
`operator new` in the engine's own tests (every "allocation counter reads 0" criterion uses it). Q4 does not
mention that an engine-side hook must live with it. Fix: add it to Q4.

**038-5 (nit) The numbers already on the page.** `docs/api/gfx3d.md`, "Costs", says a small draw costs about
110 µs of frame time; this spec's evidence says about 0.06 ms. AC-11 does not say what happens to the page's
present numbers. Fix: AC-11 replaces them or keeps them with their conditions.

**038-6 (nit) Open questions not pointed at.** X-6.

Also here: X-1 (the `.nnhs` command and the typed command), X-3 (`Stats3D`).

## Spec 039: Cached text and textures that change

**039-1 (should fix) "The same pixels" and the camera's zoom.** `docs/api/gfx.md`, "Zoom": text under a camera is
scaled by `Camera2D::zoom` (0.5 to 4; integer zooms pixel-exact, fractional ones uneven). A cached line is one
quad scaled like a sprite; glyph quads are scaled one by one. FR-4 promises equal pixels "at every scale" and
does not bound the zoom. Fix: equality at zoom 1 and with `ignore_camera`; other zooms an open question.

**039-2 (should fix) FR-15 refers to "a frame's allowed point" that no requirement defines.** Untestable as
written. Fix: FR-14 says where an update is always allowed (the game's update and draw of a frame); the plan lists
any other point.

**039-3 (should fix) Clauses no AC observes.** FR-1 (the scene binding, two caches); FR-5 (a new colour or opacity
without drawing the entry again); FR-7 (the log line); FR-13 (the size and capacity errors); FR-14 (a changed
texture on a 3D material). Fix: extend AC-2, AC-4, AC-8 and AC-12.

**039-4 (nit) Keyed entries and article XI.** FR-6 redraws entries "made from a string key" after a language
change. The cache must not need the localization module: spec 028's seam is a resolver the game gives. Fix: say
"through a resolver".

**039-5 (nit) A font's lifetime.** An entry holds pixels drawn with a font the game may release (`load_font` is
refcounted) or hot-reload. Unsaid. Fix: an open question.

**039-6 (nit) Header and pointers.** X-4 (spec 038 belongs in "Works with"), X-6.

## Spec 040: 3D presentation

**040-1 (should fix) Seven requirements state an answer of an open question.** X-6.

**040-2 (should fix) Clauses no AC observes.** FR-1 (`make_quad` itself); FR-2 (culled, counted and limited like
other draws; region, tint, rotation, pivot); FR-7 (call order among such draws); FR-8 (a material that opts out;
an opaque material stays in the opaque group); FR-12 (the parallax of infinity in stereo). AC-7's "an object in
front is drawn over it" does not test the point of FR-12: an object *farther than the sphere's radius* must still
be drawn over it. Fix: extend AC-1, AC-4, AC-5 and AC-7.

**040-3 (nit) How the options combine.** Is a draw "over everything" fogged, faded near the camera, or held by
spec 041's comfort limit? Is a background draw fogged? The spec gives each option alone. Fix: an open question
with the table the plan must fill.

**040-4 (nit) Saturation on the console.** Q3 and Q4 ask for a console spike; Q5 does not, and "after lighting,
per draw" must fit the console GPU's fixed stages beside texture, lighting and fog. Fix: add the spike to Q5.

**040-5 (nit) Vocabulary and overlap.** X-3 ("submissions"), X-4 (FR-16), X-8 (the reticle).

## Spec 041: Stereo comfort and depth for 2D

**041-1 (should fix) "Does not exist in Release".** X-2.

**041-2 (should fix) What the limit and the readout cover.** FR-9 limits "anything drawn in 3D" and FR-12 reads
"the things drawn in 3D". Unsaid: 2D drawn at a depth by FR-5 and FR-6 (the game can put a layer 20 px in front
with a limit of 8), spec 040's draws over everything and its billboards sized in pixels. Fix: an open question.

**041-3 (should fix) A layer's depth "as a view depth of the 3D camera" ties 2D to 3D.** Constitution III and XI:
`<nnh/gfx.hpp>` must not need `Camera3D`, and "a 2D game still links no 3D code". The pixel form needs nothing
from 3D. Fix: constraint XI says the depth form lives with the 3D API whatever Q9 decides for the pixel form.

**041-4 (should fix) Clauses no AC observes.** FR-2 ("none"); FR-3 (the helper that sets the stereo from intent);
FR-8 (budgets spent once; the overlay at screen depth); FR-9 (a limit behind the screen); FR-10 (the depth
query); FR-13 (the count of frames); FR-14 is named by no AC. Fix: extend AC-1, AC-2, AC-4, AC-5 and AC-8.

**041-5 (nit) Header.** X-7 (the limit may need spec 040), X-8 (the marker), X-1 (the `.nnhs` and `nnh` options).

## Spec 042: 3D motion and collision

**042-1 (should fix) "A follower" beside `PathFollower`.** `nnh/pathfinding.hpp:283`: spec 025's `PathFollower`
steers a 2D position through waypoints. This spec's follower moves along a curve by distance, and Q3 proposes a
2D curve and follower, the closest overlap. Fix: FR-6 names the existing type and says the two differ; Q3 asks
how they sit together.

**042-2 (should fix) Clauses no AC observes.** FR-1 ("without loops or cusps"; storage the game provides); FR-2
(the raw-parameter queries); FR-3 (the documented result where the path points along the reference up); FR-6
(moved by hand or by a step clock); FR-15 (the sizes on the data page). Fix: extend AC-1, AC-2, AC-4 and AC-12.

**042-3 (nit) FR-11's names.** "A layer mask, as spec 019 does": the spec should say it reuses spec 019's `Layers`
bits and its `detects` rule, not a second mask type. Fix: one sentence.

**042-4 (nit) FR-8 "without a square root"** is how, not what. Fix: state the observable part (exact yes or no,
the same bits).

**042-5 (nit) Q1 names spec numbers** (043, 044) that do not exist; numbers are given when a spec is written. Fix:
drop the numbers.

**042-6 (nit) Units and classes.** X-5 (Q7), X-1 (the data kinds), X-4 (AC-11).

## The checklist, per spec

| Check | 035 | 036 | 037 | 038 | 039 | 040 | 041 | 042 |
|-------|-----|-----|-----|-----|-----|-----|-----|-----|
| Every FR named by an AC | yes | yes | yes | yes | yes | yes | FR-14 not named | yes |
| Clauses of an FR without a check | 035-7 | 036-4 | 037-3 | 038-3 | 039-3 | 040-2 | 041-4 | 042-2 |
| Constitution: articles cited | I–VI, VIII–XII | III missing | yes | yes | yes | yes | yes | yes |
| Constitution: conflict | none | none | none (Q1 guards XII) | none (FR-13 flagged) | none | none | 041-3 | none |
| Overlap with existing API | 035-2 | 036-1 | none | 038-1, 038-4 | none | none | none | 042-1 |
| Contradiction with an implemented spec | 035-1 (030) | none | X-5 | 038-1 | 039-1 | none | none | X-5 |
| PC and 3DS both covered | yes | yes | yes | yes | yes | yes | yes | yes |
| Fake platform or pure tests named | yes | yes | yes | yes | yes | yes | yes | yes |
| Open questions listed, not decided | yes | X-6 | yes | X-6 | X-6 | X-6 | X-6 | X-6 |
| Stability class stated | yes, X-1 | yes | yes | yes, X-1 | yes | yes | yes, X-1 | yes, X-1 |
| Status `draft`, index row | yes | yes | yes | yes | yes | yes | yes | yes |

Names checked across the eight and found consistent: "channel" (035, 036), "step clock" (037, 042), "parallax"
and "infinity" (040, 041), "near fade" (040, 041), "comfort limit" (041), "the frame clock" and "whole frames"
(all), "born experimental" and "stable with experimental parts" (all, as the stability page uses them), the
evidence line "Old 3DS XL" (all). Names found inconsistent: X-3 (`Stats3D`), X-5 (angles), 035-3 ("channel"),
042-1 ("follower").

Claims about the engine that were checked and hold: `AudioGroup`, `Sound::duration()`, the 4 MB decoded limit,
`music::Options::fade_in` in seconds (035); `TextOptions` in `<nnh/gfx.hpp>`, `measure_chars`, the label's reveal
computed on the whole text, `input::set_blocked` and its separate transition block (036); no public random,
`approach` or checksum exists, `time::FixedStep` is wall-clock driven (037); `Stats3D` has no submesh count,
`region_stats(Vram)` exists (038); no texture can be created or changed in code (039); `make_plane`,
`DrawOptions3D`, `set_world_layer`, a "Costs" section in `gfx3d.md` (040); `StereoSettings`, `ScreenPoint::depth`,
`NNH_SIM_EYE` (041); `Ray3` in the stable `<nnh/math3d.hpp>`, `Sphere` and `Aabb3` in the experimental
`<nnh/mesh.hpp>`, `Vec2` fields and `TextureRef`/`SoundRef`/`MusicRef` with "did you mean" in data assets, the
16 KiB struct limit (042); the class of every header named in a constraint XII line.

## What was fixed

Every finding above was applied to the specs on the same day; all eight stay `draft`. Most fixes are words: a
pointer to an open question, a clause added to an acceptance criterion, a cross-reference. No requirement was
removed. One requirement was added (038 FR-17), so the eight now hold 132 requirements, and 13 open questions
were added (88 in all: 035 has 12, 036 has 10, 037 has 9, 038 has 12, 039 has 11, 040 has 10, 041 has 13, 042 has
11). [specs/README.md](../../specs/README.md) carries the new counts and the study's sentence on independence
was corrected (X-7).

| Finding | Fix | Where |
|---------|-----|-------|
| X-1 | The specs say that keywords, script commands, `nnh` options and data kinds are stable from the release that ships them, and ask one shared question | 035 XII, Q12; 037 Q6; 038 XII, Q12; 041 XII, Q13; 042 XII, Q11 |
| X-2 | "Compiles in Release and does nothing" | 037 FR-15, AC-7; 038 FR-17 (new), AC-12, Q11; 041 FR-17, AC-5 |
| X-3 | One quantity, "submissions": one per drawn submesh, one per billboard batch | 038 FR-10, AC-6; 040 FR-5 |
| X-4 | Every measured cost names its bench case and date | 035 AC-13; 038 FR-16; 039 header, AC-11; 040 FR-16; 041 AC-9; 042 AC-11 |
| X-5 | Radians | 037 FR-5; 042 Q7 |
| X-6 | A pointer to the open question in each requirement | 036 FR-5, FR-13; 038 FR-4, FR-8, FR-9, FR-11, FR-13; 039 FR-2, FR-10; 040 FR-2, FR-5 to FR-8, FR-11, FR-12; 041 FR-5, FR-8, FR-13, FR-15; 042 FR-1, FR-3, FR-9 |
| X-7 | Headers and the study's sentence | 039, 040, 041 headers; the study, "Proposed specs" |
| X-8 | A cross-note in each and a question | 040 FR-7; 041 FR-6, Q11 |
| 035-1 | Fades and ducks hold with the audio under spec 030's pause | FR-2, FR-4, AC-3, Q11 |
| 035-2 | "At least an interface group"; the name limits and the constant | FR-5, XII, Q1 |
| 035-3 | "Channel" against "channel count" | FR-6 |
| 035-4 | The example plays the three lines itself | AC-11 |
| 035-5 | An open question | Q10 |
| 035-6 | FR-16 reworded as an observable need | FR-16, AC-8 |
| 035-7 | Criteria extended | AC-5, AC-8, AC-9, AC-10 |
| 036-1 | FR-9 names `measure_text` and `measure_chars` | FR-9 |
| 036-2 | The mode binds to a scene like the queue; the events and the exit are tested | FR-16, AC-6 |
| 036-3 | The voice holds with the audio | FR-7 |
| 036-4 | Criteria extended | AC-1, AC-3, AC-5, AC-7 |
| 036-5 | The events carry a number the game gave the queue | FR-8 |
| 036-6 | One unit for the three counts | FR-11 |
| 036-7 | Article III cited | Constraints |
| 036-8 | The bars' stereo depth | Q6 |
| 036-9 | An open question | FR-14, Q10 |
| 037-1 | Radians | FR-5 |
| 037-2 | The 3D forms do not bring 3D math to other games; a compile check | FR-5, AC-5, III |
| 037-3 | Criteria extended | AC-1, AC-3, AC-4, AC-5, AC-7 |
| 037-4 | One `Quat` rule, shared with spec 042 | FR-11 |
| 037-5 | The clock under the pause | FR-9 |
| 037-6 | The call on a system that always flushes | FR-14 |
| 038-1 | FR-2 names today's rule; AC-2 promises verdicts, not text; the flavour is asked | FR-2, AC-2, Q10 |
| 038-2 | A requirement and a question | FR-17, Q11 |
| 038-3 | Criteria extended | AC-1, AC-3, AC-4, AC-5, AC-9 |
| 038-4 | The test framework's hook | Q4 |
| 038-5 | The page's present numbers are re-measured | AC-11 |
| 039-1 | Equality with `ignore_camera` and at zoom 1; the rest a question | FR-4, AC-2, Q10 |
| 039-2 | Where an update is always allowed | FR-14, FR-15 |
| 039-3 | Criteria extended | AC-2, AC-4, AC-8, AC-12 |
| 039-4 | A resolver, not the localization module | FR-6 |
| 039-5 | An open question | Q11 |
| 040-2 | Criteria extended; AC-7's object is behind the sphere's surface | AC-1, AC-4, AC-5, AC-7 |
| 040-3 | An open question with a proposed default | Q10 |
| 040-4 | The console spike | Q5 |
| 041-2 | An open question | FR-9, Q12 |
| 041-3 | The depth form lives with the 3D API | Constraint XI |
| 041-4 | Criteria extended; FR-14 named | AC-1, AC-2, AC-4, AC-5, AC-8 |
| 042-1 | FR-6 names `PathFollower` and asks for names that cannot be mistaken | FR-6, Q3 |
| 042-2 | Criteria extended | AC-1, AC-2, AC-4, AC-12 |
| 042-3 | Spec 019's `Layers` and `detects` | FR-11 |
| 042-4 | The observable part of "no square root" | FR-8 |
| 042-5 | No spec numbers | Q1 |

Fixes that are more than words, for the maintainer to confirm or undo:

1. **035 FR-4**: fades and ducks now **hold** under the debug pause (they ran on). Chosen because spec 030
   documents "audio holds"; Q11 keeps the other way open.
2. **035 FR-5**: "at least an interface group" replaces "at least two groups", because `Dialogue` exists.
3. **036 FR-16**: the cinematic mode ends with a scene only when bound to it (it said "the scene that began it").
4. **036 FR-8**: the events carry a queue number.
5. **037 FR-5**: angles in radians (it said turns).
6. **038 FR-17**: a new requirement (everything compiles in Release); **038 AC-2** now promises the same verdicts,
   not the same lines.
7. **039 FR-4**: "the same pixels" is promised with `ignore_camera` and at zoom 1 only.
8. **041, constraint XI**: a 2D offset stated as a 3D view depth lives with the 3D API.
9. **042 FR-11**: the layer mask is spec 019's `Layers`.
10. **038 FR-10 and 040 FR-5**: one count named "submissions".

## What remains for the maintainer

- **The 88 open questions.** None was answered here. The ones added by this review: 035 Q10 (music from memory
  under hot reload), Q11 (fades under the pause), Q12 (the class of keywords); 036 Q10 (controls as input
  actions); 038 Q11 (the meter in Release), Q12; 039 Q10 (cached text under a zoomed camera), Q11 (an entry and
  its font); 040 Q10 (how the options combine); 041 Q11 (two ways to mark a 3D target), Q12 (what the limit
  covers), Q13; 042 Q11. Extended: 035 Q1; 036 Q6; 037 Q6; 038 Q4, Q10; 040 Q5; 042 Q1, Q3, Q7.
- **One answer for four specs (X-1).** Either new keywords, script commands, `nnh` options and data kinds are
  stable from their first release (then their spelling is final in the release that ships them), or the
  stability page gains an experimental class for them. Cheapest to settle before `v1.0.0`.
- **Before `v1.0.0`, if at all**: spec 037 Q1 (flush-to-zero on by default in the simulator is free now and a
  behaviour change later).
- **Console spikes the specs ask for before their plans**: 035 Q4 (the compressed format), 037 Q2 (what the
  console's floating-point mode is), 038 Q1 (whether GPU time can be measured), 039 Q9 and Q1 (where pages live;
  a retained screen), 040 Q3, Q4 and Q5 (fog, the near fade, saturation), 042 Q5 (the curve's table size).
- **Order.** 036's voice part waits for 035; 041 Q1 waits for 040 Q4; the rest can go in any order. Two specs ask
  whether to split (035 Q2, 038 Q9) and two whether to build in parts (040 Q9, 041 Q4).
- **Two pairs to look at together**: 040 with 041 (the marker on a 3D target, the comfort limit and the near
  fade), and 036 with 039 (a page of wrapped text drawn by glyphs while it comes in and from the cache once whole).

Not checked by this review: the measurements quoted as evidence (constraint II of each spec) come from the game's
own logs through the study and were not measured again; the game's repository was not opened; no claim about
what the console's hardware can do (the GPU's stages, its floating-point mode, native audio formats) was verified,
which is why those stay open questions with a spike.

`python -I scripts/docs_tool.py check` passes with these changes.
