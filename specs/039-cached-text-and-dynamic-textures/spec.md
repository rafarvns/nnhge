# Spec 039: Cheap static 2D: cached text and textures that change

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open questions: each is decided, with its reason, when this spec's plan is written)
Author: NNHGE maintainers · Date: 2026-12-07
Depends on: [spec 004](../004-2d-graphics/spec.md) (textures, the draw list),
[spec 005](../005-text-and-builtin-font/spec.md) and [spec 029](../029-game-fonts-and-localization/spec.md) (text,
game fonts as coverage pages, `LanguageChanged`). Works with [spec 028](../028-ui-widgets/spec.md) (labels),
[spec 031](../031-hot-reload-assets/spec.md) (fonts and strings that change while the game runs),
[spec 026](../026-3d-foundation/spec.md) (a changed texture on a 3D material),
[spec 036](../036-dialogue-and-cutscenes/spec.md) (pages of a wrapped text) and
[spec 038](../038-measuring-a-frame/spec.md) (the headroom probe and the rule for measured costs) without needing
them.
Source: the game-gaps study,
[S5](../../docs/plans/2026-12-07-game-gaps.md#s5-cheap-static-2d-cached-text-and-textures-that-change) (entries G-15,
G-16; the first game's feedback entries FB-052, FB-055, FB-056). Optional for games (constitution XI).

## Problem and goal

`gfx::draw_text` draws one quad per character, every frame, whether the text changed or not. On the Old 3DS that
adds up: the first game's bottom-screen HUD cost 2.25 ms of a 16.7 ms frame, most of it labels and a radio message
that never change while they are shown. The engine offers no way out: a texture comes only from a PNG at load time,
nothing can be drawn into one, and no pixel of one can change afterwards (FB-052, FB-056). The game answered with
1,931 lines of code and tools: the simulator draws every label and every transmission, a script cuts the lines out
of the screenshots into an atlas at build time, the HUD draws one sprite per line and falls back to glyphs when a
text was edited after the bake. It worked (about 175 fewer quads gave back 1.00 to 1.50 ms per frame on the
console) but it is a build pipeline for one game, it bakes one language, and it costs a 1 MB texture. The same gap
made the game ship 24 tiny textures to make stars twinkle. After this spec a game **keeps a piece of text as a
texture the engine made once** and draws it as one quad per line with the pixels `draw_text` would give, and it can
**make a small texture in code and change its pixels**.

## User stories

- As a game developer, I want HUD labels, menu captions and a dialogue box's text to cost one quad per line instead
  of one per character, so that text stops being the largest 2D cost on the Old 3DS.
- As a game developer, I want the cached text to look exactly like `draw_text`, so that I can switch a label over
  without checking pixels by eye.
- As a game developer, I want cached text to follow a language switch and a hot-reloaded font or string file, so
  that I do not bake anything per language or rebuild to see an edit.
- As a game developer, I want the game to keep drawing correctly when the cache is full, only slower, and to be
  told, so that a missing label is never the symptom.
- As a game developer, I want to build a small texture from pixels my code computes and to change some of them
  later, so that a twinkle, a minimap, a palette strip or a damage mask needs no file per state.
- As a game developer who draws little text, I want to ignore all of this and pay nothing.

## Functional requirements

### Cached text

- **FR-1 A text cache the game owns.** A cache is created with fixed capacities (entries, and the number and size
  of its atlas pages) in one block; nothing is allocated after that. Several caches may exist (the HUD's, a menu's);
  a cache bound to a scene is cleared when the scene exits (D30).
- **FR-2 Caching a text.** The game hands the cache a text and the `TextOptions` that shape it (font, scale, wrap
  width, maximum lines, shadow, outline) and gets a small handle. The engine lays the text out exactly as
  `draw_text` would and draws its glyphs **once** into an atlas page, outside the frame's draw submission. The work
  is done at the call (load time is the intended place) and its cost per glyph is documented. (At run time and
  asked for by the game, as written here: open questions Q2 and Q3.)
- **FR-3 Drawing a cached text.** Drawing a handle at a position records **one quad per line** of the text (one
  quad when the text is a single line). Position, alignment, layer, camera or `ignore_camera`, colour and opacity
  are given at the draw, as for `draw_text`.
- **FR-4 The same pixels.** For the same text, options and whole-pixel position, a cached text and `draw_text`
  put the same pixels on the screen: on the PC and the 3DS, with the built-in font and game fonts, at every scale,
  with shadow and outline, for Latin and CJK texts, left, centred and right aligned. The promise holds with
  `ignore_camera` and under a camera at zoom 1. Under another `Camera2D::zoom` the cached line is one quad scaled
  as a sprite is, while glyphs are scaled one by one: what is promised there is open question Q10.
- **FR-5 Colour at the draw.** A text in a coverage (alpha) font is stored as coverage and coloured when drawn, so
  one cached text can be drawn in any colour and fade without being cached again. How shadow and outline colours
  are kept is part of open question Q4.
- **FR-6 Changing a cached text.** An entry's text can be replaced (the engine draws it again, in place when it
  fits). An entry made from a string **key** (specs 028 and 029's text sources) is redrawn by the engine after a
  language change and after a hot reload of its font or string table, before the next frame is drawn; an entry
  made from a borrowed or copied text is redrawn when the game says so. A key is resolved through a resolver the
  game gives the cache, as spec 028's UI does: the localization module is one such resolver, not a requirement.
  What an entry does when its font is released or reloaded is open question Q11.
- **FR-7 Full means slower, never missing.** When an entry or its pixels do not fit, the handle is still valid and
  draws with glyphs, as `draw_text` does. The cache counts these fallbacks, and a Debug or Development build logs
  the first one with the capacities that would have been enough.
- **FR-8 Releasing.** An entry can be released; its space can be reused by later entries. The whole cache can be
  cleared. A handle used after its release is detected (a generation), draws nothing and asserts in Debug and
  Development.
- **FR-9 Part of a wrapped text.** A cached wrapped text can draw a range of its lines (a page), each still one
  quad. Revealing a line character by character is not a cached draw: the game draws that one line with glyphs
  (spec 036) and the completed lines from the cache. The line range is spelled as spec 036 FR-9 spells it for
  `draw_text`.
- **FR-10 Small pages.** Pages hold coverage, not full colour, wherever the text's font is a coverage font, so a
  512 × 512 page costs a fraction of the 1 MB a full-colour texture of that size takes. Pages obey the texture
  rules (power-of-two sides, 8 to 1024) and count in the memory stats under their own tag. (The format and where
  pages live on the console: open questions Q4 and Q9.)
- **FR-11 Numbers a developer can read.** Stats: entries used and free, page area used, fallbacks, bytes, and how
  many quads cached draws recorded last frame against the glyphs they replaced.
- **FR-12 Labels may use it.** A spec 028 `Ui` can be given a cache; labels whose text is not revealing then draw
  through it with no other change to the UI's results or layout (open question Q5).

### Textures made and changed in code

- **FR-13 A texture from pixels.** A game creates a texture from a width, a height and RGBA pixels it provides,
  under the same size rule and the same `max_textures` count as loaded textures. Load-time only (it allocates
  GPU-visible memory), with the errors `load_texture` has for size and capacity.
- **FR-14 Changing pixels.** The game replaces a rectangle of such a texture's pixels. The change is visible in
  every draw of the frame in which it is made, in 2D and on 3D materials, and never tears (a frame shows the old
  or the new pixels of an update, not half). An update is always allowed from the game's update and draw of a
  frame; the API page lists any other point as allowed or not (the plan fixes the list). No allocation. The cost
  per pixel on the Old 3DS is measured and documented, with a suggested size per frame.
- **FR-15 Checked.** A rectangle outside the texture, an update of a texture that was not made in code (unless Q6
  allows it), an update at a point the page lists as not allowed (FR-14) or of a stale handle is an assert in
  Debug and Development and does nothing in Release.

### Both

- **FR-16 No hidden cost.** A game that uses neither feature links neither and draws exactly as today: the same
  recorded draws, the same pixels, the same goldens. Nothing here allocates in a frame.

## Acceptance criteria

- **AC-1** (FR-2, FR-3) Unit tests on recorded draws: a cached three-line text of 94 characters records 3 quads,
  the same text by `draw_text` 94; alignment, layer, camera and `ignore_camera` are honoured as for `draw_text`.
- **AC-2** (FR-4, FR-5) A pixel test in the simulator's offscreen mode draws a table of cases (built-in font, a
  baked game font, a BMFont, CJK, scales 1 to 4, shadow, outline, three alignments, wrapped) once with glyphs and
  once cached, and compares the two pictures: identical, with `ignore_camera` and under a camera at zoom 1. The
  same table on the console is compared by pixel read-back or by the two screenshots a script takes. One cached
  entry drawn in two colours and at half opacity gives the pictures `draw_text` gives with those values, and the
  cache's stats show it was drawn into its page once.
- **AC-3** (FR-6) Tests: after `LanguageChanged`, a keyed entry shows the new language's text on the next frame; a
  hot reload of the font redraws it (`examples/reload`'s check still passes); a borrowed entry changes only when
  told.
- **AC-4** (FR-7, FR-8) Tests: with a cache too small for its texts, every text is still drawn (glyph quads are
  recorded for the ones that did not fit) and the fallback count matches; a Debug test sees one log line for the
  first fallback, naming capacities that, used in a second run, leave no fallback; a released handle draws
  nothing and asserts in Debug; space released is used again by an entry of the same size.
- **AC-5** (FR-9) A wrapped text of six lines draws lines 3 to 4 as 2 quads at the position of a first line.
- **AC-6** (FR-10, FR-11) The memory stats show the cache's pages under their tag with the expected bytes; the
  stats' quad counts match AC-1's.
- **AC-7** (FR-12) `examples/ui` with a cache attached gives the same screenshots and the same self-check sum
  (`30400DA6`) as without.
- **AC-8** (FR-13 – FR-15) Tests on the fake platform: creating a 16 × 16 texture and updating a 4 × 4 rectangle
  passes exactly those pixels to the platform; an update in frame N is in frame N's picture (simulator pixel
  test), in a 2D draw recorded before the update and on a 3D material's probe pixel; the misuse cases assert. A
  12 × 16 texture, a 2048 × 8 one and one more than `max_textures` allows answer the errors `load_texture`
  answers for a bad size and a full table.
- **AC-9** `examples/text` gains a cached mode and a bench: a HUD of about 200 static characters and 20 changing
  ones, drawn by glyphs and cached. `examples/sprites` (or a small new example) shows an 8 × 8 texture whose pixels
  change every frame (a twinkle) and a minimap texture updated on a timer. Screenshots and a `.nnhs` check for each.
- **AC-10** (console) On the Old 3DS XL: the cached HUD of AC-9 costs at least 1 ms less per frame than the glyph
  one (the first game measured 1.00 to 1.50 ms for about 175 quads; measured with spec 038's probe if it exists,
  else by frame time under load); caching 200 characters at load takes under a target set from the run; updating
  an 8 × 8 texture every frame and a 64 × 64 one once costs under targets set from the run; 60 Hz holds.
- **AC-11** `docs/api/text.md`, `fonts.md`, `texture.md`, `gfx.md`, `ui.md` and `memory.md` are updated, with the
  measured costs and a rule of thumb: cache what stays for many frames, draw with glyphs what changes every frame.
  Each measured cost names the bench case of AC-9 that gives it and its date (spec 038 FR-16's rule, kept here
  whether or not that spec is built first).
- **AC-12** (FR-1, FR-16) The tests' allocation counter reads 0 over 600 frames of cached draws, entry changes and
  pixel updates; with no cache and no created texture, the recorded draws and the goldens of `examples/text`,
  `examples/sprites` and `examples/ui` are unchanged. Two caches hold the same text without sharing an entry, and
  a cache bound to a scene is empty after that scene's `on_exit` while the other keeps its entries.

## Non-goals

- **A general draw target** (drawing sprites or 3D into a texture) and a **retained screen** ("keep the last
  frame"). They are the larger alternative of FB-056 and stay an open question (Q1), not a promise of this spec.
- Caching text that changes every frame (a score, a timer): glyphs remain the right tool, and the docs say so.
- Rich text, per-character effects, or text on 3D surfaces beyond using a cache page as any texture is used.
- Changing a mesh's vertices or colours after it is made (open question Q7).
- Packing a game's sprites into atlases at build time, texture compression, mipmaps.
- Baking text at build time: the first game's approach, which this spec replaces for games.

## Constraints

- **I**: the same API and the same pixels on the PC and the 3DS; no platform `#ifdef` in public headers. The
  platform work (uploading pixels in the console's texture layout, a coverage format) is behind the contract.
- **II**: the evidence is from an Old 3DS XL in stereo, Development build. Bottom-screen HUD of 206 to 218 quads:
  2.25 ms per frame; a glyph quad costs about 7 µs; a radio message of 94 glyph quads became 4 sprites; baking the
  labels (about 175 fewer quads) gave back 1.00 ms in the stage and 1.50 ms in the boss fight. A full-colour
  512 × 512 atlas cost 1,048,576 B of the 32 MB linear heap. One image covering the whole bottom screen cost 0.50
  to 0.75 ms **more** than the atlas, because it fills every pixel every frame: the gain comes from fewer quads
  over a small area, not from one big quad. Pages and created textures obey the texture size rule and the memory
  budgets, and the simulator enforces the same limits.
- **III**: no heavy include in `<nnh/gfx.hpp>` or `<nnh/texture.hpp>`; a game's build time does not change.
- **V**: no exceptions, no RTTI, no heap allocation per frame, no hidden caching: the game decides what is cached
  (open question Q3).
- **VI**: layout equality and cache bookkeeping are pure logic, tested first; pixels are verified by the
  simulator's pixel tests, screenshots and the 3DS.
- **VIII**: header comments, the API pages and the example modes ship with the code.
- **X**: pixel updates are bounds-checked; nothing reads outside the game's buffer.
- **XI**: both features are optional and independent of each other and of the UI.
- **XII (stability)**: `<nnh/gfx.hpp>` and `<nnh/texture.hpp>` are stable headers; everything here is **additive
  and born experimental** (new functions and types; the headers become "stable with experimental parts"), or
  lives in a new experimental header (open question Q8). No existing call changes its pixels.

## Open questions

- [ ] **Q1 How far this spec goes.** Cached text and pixel updates only (recommended: smaller, and it is what the
  console measurements ask for), or also a draw target or a retained screen? A short console spike could say what
  "keep the bottom screen's last frame" would save and whether the two display buffers allow it.
- [ ] **Q2 When the pixels are made.** At run time on the console (handles languages, edits and dynamic text; costs
  load time, to be measured), or at build time from the game's string files (free at load, static texts only)?
  Recommendation: run time.
- [ ] **Q3 Explicit or automatic.** The game asks for caching (FR-2), or the engine caches `draw_text` calls it
  sees repeated? Recommendation: explicit; automatic caching hides memory and cost (constitution V).
- [ ] **Q4 The page format.** 4-bit coverage as game fonts use, 8-bit, or full colour for colour fonts; and are a
  text's shadow and outline stored in the same entry or drawn as a second quad?
- [ ] **Q5 UI labels (FR-12)** in this spec or a later step?
- [ ] **Q6 Updating loaded textures.** May a texture loaded from an asset be updated too (and what then happens on
  a hot reload), or only textures made in code?
- [ ] **Q7 Mesh colours.** The first game wanted per-star brightness on one mesh. Is changing a mesh's vertex
  colours part of this spec, a later one, or left to the texture update?
- [ ] **Q8 Where the API lives**: additions to the stable headers, or a new `<nnh/text_cache.hpp>`?
- [ ] **Q9 Where pages live on the console** (linear memory or VRAM) and what an upload costs: needs a console
  measurement before the plan fixes capacities.
- [ ] **Q10 Cached text under a zoomed camera.** `Camera2D::zoom` (0.5 to 4) scales text glyph by glyph; a cached
  line is one quad scaled like a sprite. Promise equal pixels at whole zooms (2, 3, 4) too, only "as a sprite of
  those pixels would look" at fractional zooms, or draw cached text with glyphs whenever the zoom is not 1?
- [ ] **Q11 An entry and its font.** A game font is refcounted and can be released or hot-reloaded. Does an entry
  keep its font alive, fall back to glyphs of the built-in font like a stale `FontRef`, or become an assert?
