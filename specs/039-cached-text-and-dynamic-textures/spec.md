# Spec 039: Cheap static 2D: cached text and textures that change

Status: approved 2026-12-07 (the maintainer approved specs 035–042 together and delegated the order and the open questions); the eleven open questions decided under that delegation when the plan was written (2026-12-08): [plan](plan.md), [tasks](tasks.md), decisions D68 and D69; **part A implemented 2026-12-08, console and Linux checks passed, budgets set** (console: Old 3DS XL, 2026-12-08 and 2026-12-09; cached text, textures from pixels; [reviewed](../../docs/reviews/2026-12-08-spec-039.md) and checked on Linux the same day); part B (UI labels, font roles, colour fonts) after part A's console run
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

- [x] **Q1 How far this spec goes.** Cached text and pixel updates only (recommended: smaller, and it is what the
  console measurements ask for), or also a draw target or a retained screen? A short console spike could say what
  "keep the bottom screen's last frame" would save and whether the two display buffers allow it.
  **Decided (2026-12-07, delegated by the maintainer):** cached text and pixel updates only, as recommended. The
  console numbers (constraint II) say the cost is the number of quads, which this spec removes; a draw target and a
  retained screen stay non-goals, and their spike is not needed by anything here (a later spec may ask for it).
- [x] **Q2 When the pixels are made.** At run time on the console (handles languages, edits and dynamic text; costs
  load time, to be measured), or at build time from the game's string files (free at load, static texts only)?
  Recommendation: run time.
  **Decided (2026-12-07, delegated by the maintainer):** at run time, at the game's call, as recommended: it follows
  languages, edits and hot reloads with no build step, and the first game's build-time bake is what this replaces.
  The cost is measured on the console (AC-10, 2026-12-09: the cached HUD gives back 1.97 ms a frame) and documented.
- [x] **Q3 Explicit or automatic.** The game asks for caching (FR-2), or the engine caches `draw_text` calls it
  sees repeated? Recommendation: explicit; automatic caching hides memory and cost (constitution V).
  **Decided (2026-12-07, delegated by the maintainer):** explicit, as recommended (constitution V): the game creates
  the cache, adds entries and draws handles; `draw_text` is unchanged.
- [x] **Q4 The page format.** 4-bit coverage as game fonts use, 8-bit, or full colour for colour fonts; and are a
  text's shadow and outline stored in the same entry or drawn as a second quad?
  **Decided (2026-12-07, delegated by the maintainer):** pages are coverage textures made exactly as game font pages
  are (`texture_create_alpha`: 16 levels, 1 byte a texel on the console), so every glyph texel keeps its value and
  the built-in font's are 0 or 255. A line is stored at scale 1 as up to two strips, the glyphs' and (for an
  outlined text) the outline glyphs'; the shadow reuses the glyph strip, drawn one scaled pixel down-right. So a
  cached line draws as one quad per layer (shadow, outline, glyph), and **all three colours are given at the draw**,
  not only the text's. Why: the smallest format that holds every glyph exactly, and one entry serves every colour.
  The one difference this allows from `draw_text` (FR-4) is the order of layers where two characters' pixels
  overlap: glyph by glyph draws the second character's shadow or outline over the first one's glyph, the cache draws
  all shadows, then all outlines, then all glyphs. The built-in font never overlaps (8-pixel cells, glyphs inside
  columns 1–6, the shadow one pixel right), so its texts are identical in every case; for a game font the plan
  computes the overlapping pixels from the layout and the pixel tests require every other pixel to be equal.
  A pre-coloured (RGBA) font's text is not cached in part A: it draws with glyphs and counts as a fallback (FR-7).
- [x] **Q5 UI labels (FR-12)** in this spec or a later step?
  **Decided (2026-12-07, delegated by the maintainer):** in this spec, as **part B**, built after part A's console
  run confirms the gain (AC-10): the UI's text seam then draws labels through a given cache. Why: part A is the
  engine's own text and texture work, already a full step; the UI only consumes it.
- [x] **Q6 Updating loaded textures.** May a texture loaded from an asset be updated too (and what then happens on
  a hot reload), or only textures made in code?
  **Decided (2026-12-07, delegated by the maintainer):** only textures made in code; an update of a loaded texture
  asserts (FR-15). Why: no interplay with spec 031's reload to define, and a game that wants to edit a loaded image
  can make a texture from its pixels.
- [x] **Q7 Mesh colours.** The first game wanted per-star brightness on one mesh. Is changing a mesh's vertex
  colours part of this spec, a later one, or left to the texture update?
  **Decided (2026-12-07, delegated by the maintainer):** not in this spec (a non-goal stays one); the texture update
  covers the case (each star samples its own texel of a small texture the game changes). A later spec may add it.
- [x] **Q8 Where the API lives**: additions to the stable headers, or a new `<nnh/text_cache.hpp>`?
  **Decided (2026-12-07, delegated by the maintainer):** two new experimental headers, `<nnh/text_cache.hpp>` and
  `<nnh/texture_pixels.hpp>`; `<nnh/gfx.hpp>` and `<nnh/texture.hpp>` do not change. A cached draw takes the stable
  `TextOptions` (its drawing fields), so switching a label over is one call. Why: constitution XII at no cost, and
  constraint III (the stable headers gain no include).
- [x] **Q9 Where pages live on the console** (linear memory or VRAM) and what an upload costs: needs a console
  measurement before the plan fixes capacities.
  **Decided (2026-12-07, delegated by the maintainer):** linear memory, as every texture today: the CPU writes the
  texels in the GPU's tiled order and flushes the data cache, the platform's own business behind the contract, so a
  move to VRAM later changes no core code. The capacities are the game's (`TextCacheDesc`) with defaults that hold on
  the Old 3DS whatever the cost (one 256 × 256 page, 64 KB). The console spike (2026-12-08, `examples/pixels`
  `bench.nnhs`) measured 94.1 ns a pixel written and flushed; caching 200 characters took 3.767 ms (`examples/text`
  `cached_bench.nnhs`, 2026-12-09); the docs have the numbers.
- [x] **Q10 Cached text under a zoomed camera.** `Camera2D::zoom` (0.5 to 4) scales text glyph by glyph; a cached
  line is one quad scaled like a sprite. Promise equal pixels at whole zooms (2, 3, 4) too, only "as a sprite of
  those pixels would look" at fractional zooms, or draw cached text with glyphs whenever the zoom is not 1?
  **Decided (2026-12-07, delegated by the maintainer):** equal pixels are promised with `ignore_camera` and at zoom 1
  only; at any other zoom a cached line is drawn as a sprite of those pixels is (no glyph fallback). Why: the
  smallest promise FR-4 needs, and a zoomed HUD label is rare; the pixel test also runs zoom 2 and reports, so the
  docs can say what is seen there.
- [x] **Q11 An entry and its font.** A game font is refcounted and can be released or hot-reloaded. Does an entry
  keep its font alive, fall back to glyphs of the built-in font like a stale `FontRef`, or become an assert?
  **Decided (2026-12-07, delegated by the maintainer):** the entry does not keep the font alive. Its draw then does
  what `draw_text` does with that stale `FontRef` (the built-in font's glyphs), counted as a fallback. A hot reload of
  the font redraws the entry's pixels before its next draw (FR-6). Why: `draw_text`'s behaviour, so "the same pixels"
  still holds, and no hidden lifetime.

## Decisions taken while planning (2026-12-08)

Clarifications of FRs the plan needed, recorded here so the spec stays the reference:

- **FR-3**: "one quad per line" is per layer: a line with a shadow is two quads, with an outline three (a glyph
  draw is two or three per character).
- **FR-6**: keys and fonts are followed by the engine without the localization module: the core text module keeps a
  counter that `loc` bumps when a language switch or a string reload takes effect and the font module bumps on a
  font reload; a cache compares it at its first call of a frame and redraws its keyed entries (and, after a font
  reload, its entries in game fonts) then. An entry keeps the `FontRef` it was added with: a language that swaps
  role fonts needs the game to set the entry again (part B adds font roles).
- **FR-7**: "full" is the pixels (pages and strips): the handle stays valid and draws with glyphs. The entry records
  and the bytes for copied texts are capacities the game declares, like a pool's: going past them asserts in
  Debug/Development and returns an empty handle in Release (nothing can be drawn without a record for its text).
- **FR-7 log**: written once, at the cache's first call after the frame in which the first fallback happened, so
  the capacities it names are computed over every text that frame asked for (a replay of the packer).
- **FR-9**: a cached draw with `max_chars ≥ 0` draws with glyphs (the line coming in), not counted as a fallback.
- **FR-14**: an update is allowed anywhere on the main thread after `init()`. Inside a frame (the game's update and
  draw, events, scene update and draw) and before the first frame it costs only the write; between two frames
  (scene `on_enter`/`on_exit`, transitions' callbacks) the engine first waits for the GPU to finish the frame it is
  drawing (the wait the next frame would do anyway). Two updates of a texture in one frame: the frame shows the
  last. After `shutdown()` and from another thread it is a misuse (FR-15).
- **AC-2**: the simulator's comparison is a new `.nnhs` line, `expect-same-picture NAME_A NAME_B`, which compares two
  screenshots of the script pixel by pixel (the console run uses it too).

## For the maintainer

Decisions taken for you that you may want to look at again (all in new experimental headers, so each is cheap to
change):

1. **Shadow and outline layers** (Q4): one quad per layer per line, all three colours at the draw. Where two
   characters of a game font overlap, the cache draws every glyph over every outline and shadow; glyph by glyph
   draws a later character's outline over an earlier glyph. The built-in font is identical in every case.
2. **UI labels are part B** (Q5), after the console says how much a cached HUD saves.
3. **Pre-coloured fonts are not cached** in part A (Q4): they draw with glyphs and count as fallbacks.
4. **Only textures made in code can change** (Q6); a loaded one asserts.
5. **Equal pixels only at zoom 1 and with `ignore_camera`** (Q10).
6. **An entry's font can go away** (Q11): it then draws like `draw_text` with a stale font (built-in glyphs).
7. **Updates between frames wait for the GPU** (FR-14): a texture changed in `on_enter` costs one GPU wait.
8. **Records and copied-text bytes are declared capacities** (FR-7): only the pixels fall back to glyphs when full.
9. **A new script line** `expect-same-picture` (AC-2), stable from the release that ships it, as the other lines.
