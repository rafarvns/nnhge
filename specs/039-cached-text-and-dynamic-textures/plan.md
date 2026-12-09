# Plan 039: Cheap static 2D: cached text and textures that change

Status: approved 2026-12-08 (written under the maintainer's delegation of specs 035–042; decisions D68, D69); **part A implemented 2026-12-08, console and Linux checks passed, budgets set** (console 2026-12-08/09)
Spec: [spec.md](spec.md) · Tasks: [tasks.md](tasks.md)

**Part A** is built now, on the PC, the Linux VM and in the 3DS code: textures made and changed in code (FR-13 –
FR-15), the text cache (FR-1 – FR-11), FR-16 for both, the `.nnhs` comparison line, the examples and their console
scripts. Its console run (the costs of AC-10, the Q9 spike, the pixel comparison on the console) passed on 2026-12-08/09.
**Part B** is spec Q5 and two follow-ups: UI labels through a cache (FR-12, AC-7), font roles for keyed entries
(a language that swaps role fonts), and pre-coloured fonts in RGBA pages; planned here, built after part A's
console run.

The branch `feat/039-cached-text-and-dynamic-textures` stacks on spec 041's part A (specs 035, 036, 037, 040 and 041
are present: spec 036's `TextOptions` window, spec 041's draw-list parallax).

## Constitution Check (before design)

| Article | OK? | Note |
|---------|-----|------|
| I Same code everywhere | ✅ | One API. Layout, packing, glyph composition, fallbacks and the draw are core code; the platforms gain two contract functions (write a rectangle of a texture, read a rectangle of a coverage texture) with the same meaning everywhere. The 3DS's tiled order and cache flush stay in `engine/platforms/3ds/` |
| II 3DS constraint | ✅ | The point of the spec: fewer quads (constraint II's 7 µs each). Pages are 1 byte a texel (a 256 × 256 page = 64 KB, not the 1 MB of the game's RGBA atlas); one page by default; the cache block ~10 KB at the defaults. No per-frame allocation. The GPU wait between frames (FR-14) is the wait `begin_frame` does anyway, moved earlier; measured on the console (pending) |
| III Build speed | ✅ | Two new headers, each including only `<nnh/gfx.hpp>`/`<nnh/texture.hpp>`, `<nnh/result.hpp>` and the small-function header; the stable headers gain nothing. One concept per new `.cpp` |
| IV Event-driven | ✅ | No events: a cache is queried (stats) and drawn; language and reload changes are followed through a counter (query for state) |
| V No hidden costs | ✅ | Explicit (Q3): the game creates the cache and adds texts; `draw_text` unchanged. Fallbacks are counted and logged; the GPU wait between frames is documented and counted in the cache's and the texture's stats |
| VI Spec + test first | ✅ | The span allocator, the strip packer, the glyph composition, the line strips, the overlap mask and the capacity replay are pure and tested first; the fake platform's texture copies and draw log for integration; the simulator and the console by screenshots |
| VII Small files | ✅ | `src/text_cache/` with one concept per file (packer, compose, entries, draw, follow, stats, scene); `src/gfx/texture_pixels.cpp`; one platform file per backend function |
| VIII Documented API | ✅ | Header comments, `docs/api/text-cache.md` (new), sections in `text.md`, `fonts.md`, `texture.md`, `gfx.md`, `memory.md`, the testing guide (the new script line), the examples' modes |
| IX Clean and legal | ✅ | Own code; Morton order as the existing 3DS texture code does it |
| X Safe by default | ✅ | Rectangles are clipped and asserted, sources and handles checked (generations), every write bounded by the page and the game's pitch; nothing reads beyond the game's buffer (`height × pitch`) |
| XI Opt-in, never in the way | ✅ | Two separate modules: a game that calls neither links neither (the contract functions live in their own platform objects; the core text module gains one counter) |
| XII Keep the promise | ✅ | New experimental headers only; the stable headers and every existing call keep their pixels and goldens; the `.nnhs` line stable from its release (as spec 041's options) |

## Design

### Decisions

- **D68 (new):** the text cache: run-time, explicit, game-owned caches of fixed capacity in one block; a text laid
  out by `draw_text`'s own code and composed at scale 1 into coverage strips (glyph and outline) on shelf-packed
  coverage pages; drawn as one sprite command per line and layer with the colours of the draw; full pixels fall back
  to glyphs; keys and fonts followed through a core text counter. See
  [decisions.md](../../docs/architecture/decisions.md).
- **D69 (new):** textures changed in code: `create_texture` from RGBA pixels and `update_texture` by rectangle,
  through two new contract functions (`texture_update`, `texture_read_alpha`); a write between two frames first waits
  for the GPU; the console writes linear memory in the GPU's tiled order and flushes the data cache.
- D47 holds (the GPU wait is the same contract call `finish_frames` the shutdown uses; nothing is freed early). D49
  holds (pages are made by `texture_from_page`, as font pages are). D63 holds (the cache's window is spec 036's
  `first_line`/`line_count`, laid out as the whole text). D30 holds (`bind(scene)` clears after `on_exit`). D66 holds
  (a cached line is a sprite command: it carries the scope's parallax like any draw).

### The answers in short

Q1 cached text and pixel updates only. Q2 run time. Q3 explicit. Q4 coverage pages as font pages; glyph and outline
strips; shadow by the glyph strip; colours at the draw; colour fonts fall back (part B). Q5 part B. Q6 only textures
made in code. Q7 not here. Q8 two new experimental headers. Q9 linear memory; the spike measured 94.1 ns a pixel (2026-12-08). Q10 equal at zoom 1 and
`ignore_camera`. Q11 the entry doesn't keep the font; stale = `draw_text`'s stale behaviour.

### Public API

`<nnh/texture_pixels.hpp>` (new, experimental; includes `<nnh/texture.hpp>`, `<nnh/math.hpp>`):

```cpp
namespace nnh {

/// A texture from RGBA8 pixels the game computes (FR-13): `width` × `height`, row-major, top row first, 4 bytes a pixel;
/// `rgba` null = transparent. Same size rule (powers of two, 8..1024), max_textures count and memory as load_texture.
/// Load time (it allocates GPU memory). Errors: InvalidArgument (size), LimitReached (table full), Corrupted (no GPU
/// memory), Unsupported (before init()).
Result<Texture> create_texture(int width, int height, const void* rgba = nullptr);

/// Replaces `rect` of a texture made by create_texture() with `rgba` (`rect.w` × `rect.h` pixels, rows `pitch` bytes
/// apart; 0 = rect.w × 4). Every draw of the current frame shows the new pixels (2D and 3D materials); a frame shows the
/// last update of a texture, never part of one. Allowed anywhere on the main thread after init(): inside a frame it
/// costs the write; between two frames (on_enter, on_exit, transition callbacks) the engine first waits for the GPU
/// (docs/api/texture.md#changing-pixels). No allocation. A rectangle not inside the texture, a loaded texture, an empty
/// or stale handle or a null `rgba`: assert in Debug/Development, nothing in Release (FR-15).
void update_texture(Texture& texture, Rect rect, const void* rgba, int pitch = 0);

/// What update_texture() has cost (FR-14 numbers for the docs and the benches).
struct TexturePixelStats {
    std::uint32_t updates = 0;      ///< since init()
    std::uint64_t pixels = 0;       ///< written since init()
    std::uint32_t gpu_waits = 0;    ///< updates (and cache writes) between frames that waited for the GPU
};
TexturePixelStats texture_pixel_stats();

} // namespace nnh
```

`Rect` here is whole pixels (`x`, `y`, `w`, `h` must be integers; a fraction asserts).

`<nnh/text_cache.hpp>` (new, experimental; includes `<nnh/gfx.hpp>`, `<nnh/result.hpp>`, `nnh/detail/small_function.hpp`):

```cpp
namespace nnh {
class Scene;

/// An entry's text: a copy into the cache's text bytes (a string converts to one), a pointer the game keeps alive while
/// the entry lives (refresh() after editing it), or a key the cache's resolver turns into text.
class CacheText { /* as DialogueText: copy / borrow / key / name; kind(), text(), key_value() */ };

/// Text for a key; valid until the next language switch or string reload. null = "".
using TextCacheResolver = detail::SmallFunction<const char*(std::uint32_t key)>;

/// A cached text (FR-2): 16-bit slot + 16-bit generation; {} = none. A value; stale after release()/clear().
struct CachedText {
    std::uint32_t bits = 0;
    constexpr bool empty() const { return bits == 0; }
};

struct TextCacheDesc {
    int entries = 64;          ///< live entries (1..4096)
    int lines = 128;           ///< strips: a line takes one, two with an outline (1..16384)
    int text_bytes = 2048;     ///< copied texts, NULs included (0..1 MiB)
    int pages = 1;             ///< coverage pages (1..16), each one max_textures slot
    int page_size = 256;       ///< sides of a page: power of two 64..1024 (256: 64 KB on the console)
    TextCacheResolver resolver{};
};

struct TextCacheStats {
    int entries = 0, max_entries = 0;
    int lines = 0, max_lines = 0;
    int text_bytes = 0, max_text_bytes = 0;
    std::size_t page_area_used = 0, page_area = 0; ///< texels in strips / in pages
    std::size_t bytes = 0;                          ///< the block and the pages (as the console counts them)
    int fallbacks = 0;            ///< entries drawing with glyphs now (pixels full, colour font, stale font, box > 1)
    int fallbacks_total = 0;      ///< since create()
    int quads_last_frame = 0;     ///< sprite commands cached draws recorded last frame
    int glyphs_last_frame = 0;    ///< glyph commands those draws replaced (what draw_text would have recorded)
    int composed_glyphs = 0;      ///< glyphs composed into pages since create() (AC-2: once per entry)
    int gpu_waits = 0;            ///< writes between frames that waited for the GPU
    // capacities the cache would have needed so far (the FR-7 log's numbers)
    int needed_entries = 0, needed_lines = 0, needed_text_bytes = 0, needed_pages = 0;
};

/// A text cache (FR-1): one block (tag `text_cache`) and `pages` coverage textures made by create(); nothing allocated
/// after. Move-only; destroying it releases its pages (after the GPU is done with them, D47) and unbinds it.
class TextCache {
public:
    static Result<TextCache> create(const TextCacheDesc& desc = {});

    /// Lays out `text` as draw_text would with `shape` (font, scale, wrap_width, max_lines, shadow, outline_color.a > 0;
    /// its colours, alignment, layer and camera are the draw's) and composes its glyphs into the pages now (FR-2).
    /// Records or text bytes full: asserts (Debug/Development), {} (Release). Pixels full: a valid entry that draws
    /// with glyphs (FR-7). Allowed where update_texture() is (a GPU wait between frames).
    CachedText add(CacheText text, const TextOptions& shape = {});
    void set(CachedText entry, CacheText text);   ///< new text, same shape; in place when its strips fit (FR-6)
    void refresh(CachedText entry);               ///< a borrowed text changed: compose again
    void release(CachedText entry);               ///< FR-8; its space is reused from the next frame
    void clear();                                 ///< every entry (handles become stale)
    bool valid(CachedText entry) const;
    int line_count(CachedText entry) const;       ///< its wrapped lines (0 for a stale handle)
    Vec2 size(CachedText entry) const;            ///< measure_text of its text and shape

    /// Records the entry like draw_text(screen, position, text, options) (FR-3 – FR-5, FR-9): one sprite per line and
    /// layer (shadow, outline, glyph), colours, alignment, layer, ignore_camera, first_line and line_count from
    /// `options`; its shape fields must equal the entry's (assert). max_chars ≥ 0 draws with glyphs. A stale handle
    /// draws nothing and asserts (FR-8). Only inside a frame. No allocation.
    void draw(Screen screen, CachedText entry, Vec2 position, const TextOptions& options = {});

    void set_resolver(TextCacheResolver resolver);
    /// Keys resolved and composed again now (also done by the engine after a language switch or a string reload).
    void text_changed();

    void bind(Scene& scene);  ///< D30: cleared after the scene's on_exit()
    void unbind();

    TextCacheStats stats() const;
    // move-only plumbing as DialogueQueue
};

} // namespace nnh
```

### How an entry is made (`add`)

1. **First call of a frame** (`follow.cpp`): if the core text counter moved since the cache last looked, keyed
   entries are resolved and composed again, and after a font reload the entries in game fonts too; pending releases
   from an earlier frame join the free spans; a pending FR-7 log is written.
2. **Source**: copy into the text bytes (span allocator, first fit); borrow keeps the pointer; key → resolver.
3. **Lines**: the text is laid out by `draw_text`'s code (`face_for`, `walk_run`, the wrapper, `align_offset` is
   *not* applied: alignment is the draw's). Each line gives its glyph rectangles at scale 1 relative to the line's
   pen origin (glyph `ox/oy`, outline records, the ellipsis, the replacement glyph) and its width
   (`text_line_width`). A line's strip is the union of its glyph rectangles (and, for the outline strip, of its
   outline rectangles); an empty line takes no strip.
4. **Fallback reasons** (FR-7, D68): no strip space; a pre-coloured font (part B); a hollow box at scale > 1 (the box
   is a 1-pixel outline whatever the scale); the line wider than a page. The entry is then valid and draws with
   glyphs; counted, and the first reason logged (below).
5. **Compose** (`compose.cpp`, pure on byte rows): the strip's rows in the cache's scratch (page width × 64 rows),
   cleared, each glyph's coverage written at its offset: built-in glyphs from `kBuiltinFont` (0 or 255), game glyphs
   read from their font page through `platform::texture_read_alpha` (one rectangle per glyph). Two glyphs touching
   one texel: `a + b − a·b / 255`, rounded to a multiple of 17 (only in the overlap mask, FR-4). Then one
   `platform::texture_update` of the strip's rectangle on its page.
6. **Write rule** (FR-14, D69): `detail::gpu_wait_if_between_frames()` before the first write of a call.

### How an entry is drawn

For each drawn line `i` of the window (`first_line`, `line_count`; row `r = i − first_line`):
`x0 = align_offset(options.align, line.width)`, the line's top-left `origin + (x0, r × line_height) × s` and the
strip's `(sx, sy)` offset, the same float arithmetic as `text_draw.cpp` (`origin.x + float(px) × s`), so the quad
lands where the glyphs would. Commands (`DrawCommand`, kind Sprite, the page's slot and generation, region = strip,
scale `{s, s}`): the shadow (glyph strip at `+s, +s`, `shadow_color`) when the entry has a shadow, the outline strip
(`outline_color`) when it has one and `outline_color.a > 0`, the glyph strip (`color`). Stats add the quads and the
glyph count the line replaces (its glyphs, plus shadows and outlines as `draw_text` counts them). A fallback entry
calls `draw_text` with its text and the given options.

### Pages and packing

- **Shelves** (`strip_packer.cpp`, pure): a page holds up to 32 shelves stacked from the top; a strip goes to the
  first shelf of its height class (heights rounded up to a multiple of 4) with a free span wide enough (first fit),
  else a new shelf where room is left, else the next page; else it fails (fallback).
- **Spans** (`span_alloc.cpp`, pure, also used for the text bytes): a fixed array of free spans per shelf (16),
  merged on free; a free that would need a 17th span keeps the smaller gap lost until the shelf empties (counted).
- **Quarantine** (FR-8, D47 spirit): a released or replaced strip's span is freed at the cache's first call of a
  later frame, so a draw recorded earlier in the same frame never shows another entry's pixels. `set()` in place
  (FR-6) rewrites the entry's own strips when each new line fits its old span (the entry's earlier draws of the frame
  then show the new text, as for a texture update).
- **Capacity replay** (`capacity.cpp`, pure): the strip sizes asked for so far (live entries, then the failed ones,
  in order) packed again with 1, 2, … 16 pages until none fails, giving `needed_pages` (with the strips, entries and
  text bytes high-water marks). Debug/Development keep the failed sizes in a small ring (64) in the block.

### The FR-7 log

Once per cache, at its first call of the frame after the first fallback: `text cache: 3 texts drew with glyphs
(pages full); enough: pages = 2 (page_size 256), lines = 140` — or the other reason. Release: no log, the counts
only.

### Following languages and fonts (FR-6, Q11)

`detail::g_text_epoch` (a `std::uint32_t` in `src/text/text_epoch.cpp`, core text) is bumped by `loc` where a
switch takes effect and where a string reload is applied, and by `font_reload.cpp` on commit, with a bit saying
which (`kEpochStrings`, `kEpochFonts`). The cache keeps the value it saw. A stale `FontRef` (released font) is
checked at the draw through `g_font_resolve` (null when no font was ever loaded): the entry draws with `draw_text`
(built-in glyphs, as `draw_text` does with that ref) and counts a fallback.

### Textures from pixels (FR-13 – FR-15)

- `create_texture` checks the size rule (`texture_rules.hpp`), then `platform::texture_create_rgba` (a null `rgba`
  becomes a transient zeroed buffer from the load-time allocator, freed at once), the texture table with a new
  `TextureData::made_in_code` flag, Linear memory under `textures`. Cache pages are made the same way through
  `texture_from_page` (a zeroed coverage buffer).
- `update_texture` checks (FR-15), clips nothing (an outside rectangle asserts), waits if between frames, calls
  `platform::texture_update(handle, x, y, w, h, rgba, pitch)`, counts.
- `detail::gpu_wait_if_between_frames()` (app.cpp): `if (!g_frame_open && g_gpu_busy) { platform::finish_frames();
  g_gpu_busy = false; ++waits; }`. Retired textures still wait for `gfx_gpu_idle` at the next begin (unchanged).

### Contract (D69)

`nnh/platform/video.hpp` gains, declared last (spec 029's rule, so earlier declarations keep their lines):

```cpp
/// Replaces the w × h rectangle at (x, y) of a texture made by texture_create_rgba() (`pixels` RGBA8) or
/// texture_create_alpha() (`pixels` coverage bytes, multiples of 17), rows `pitch` bytes apart. Core calls it only
/// when the GPU uses no submitted frame (D69): inside a frame or after finish_frames(). The rectangle is inside the
/// texture. Must not allocate. A frame drawn after it shows the new texels in 2D and 3D.
void texture_update(TextureHandle texture, int x, int y, int w, int h, const void* pixels, int pitch);

/// Reads the w × h rectangle at (x, y) of a texture made by texture_create_alpha() as coverage bytes (multiples of 17),
/// rows `pitch` bytes apart. Any time. Must not allocate.
void texture_read_alpha(TextureHandle texture, int x, int y, int w, int h, std::uint8_t* out, int pitch);
```

### Events introduced

None (spec IV: a cache is queried; changes are followed through a counter).

### Files

| File | New/changed | Responsibility |
|------|-------------|----------------|
| `engine/core/include/nnh/texture_pixels.hpp` | new | `create_texture`, `update_texture`, `texture_pixel_stats` |
| `engine/core/include/nnh/text_cache.hpp` | new | `CacheText`, `CachedText`, `TextCacheDesc`, `TextCacheStats`, `TextCache` |
| `engine/core/contract/nnh/platform/video.hpp` | changed | `texture_update`, `texture_read_alpha` (declared last) |
| `engine/core/src/gfx/texture_pixels.cpp` | new | FR-13 – FR-15 |
| `engine/core/src/gfx/texture_table.hpp/.cpp` | changed | `TextureData::made_in_code` |
| `engine/core/src/app/app.cpp`, `app_internal` header | changed | `gpu_wait_if_between_frames()` and its count |
| `engine/core/src/text/text_epoch.cpp/.hpp` | new | the language/font counter |
| `engine/core/src/loc/loc_switch.cpp`, `loc_reload.cpp`, `src/font/font_reload.cpp` | changed | bump the counter |
| `engine/core/src/text_cache/span_alloc.hpp/.cpp` | new | pure first-fit spans with merge (strips, text bytes) |
| `engine/core/src/text_cache/strip_packer.hpp/.cpp` | new | pure shelves on pages |
| `engine/core/src/text_cache/capacity.hpp/.cpp` | new | pure replay → needed capacities |
| `engine/core/src/text_cache/line_strips.hpp/.cpp` | new | a text's lines → glyph rectangles and strips at scale 1 (the layout, no drawing) |
| `engine/core/src/text_cache/compose.hpp/.cpp` | new | pure composition of a strip's coverage; the overlap rule |
| `engine/core/src/text_cache/cache_block.hpp` | new | the block's layout (records, strips, spans, text bytes, scratch, ring) |
| `engine/core/src/text_cache/cache_create.cpp` | new | create, destroy, move, stats |
| `engine/core/src/text_cache/cache_entries.cpp` | new | add, set, refresh, release, clear, quarantine |
| `engine/core/src/text_cache/cache_draw.cpp` | new | draw, the fallback draw, the frame's counts |
| `engine/core/src/text_cache/cache_follow.cpp` | new | first call of a frame: counter, releases, the FR-7 log |
| `engine/core/src/text_cache/cache_scene.cpp` | new | bind/unbind (D30) |
| `engine/core/CMakeLists.txt` | changed | sources |
| `engine/platforms/pc/src/texture_update_pc.cpp` | new | `SDL_UpdateTexture` by rows (alpha expanded through a 4 KB stack row); the 3D texel copy updated; coverage copies kept for `texture_read_alpha` (`texture_alpha_pc.cpp` stores them as a property) |
| `engine/platforms/3ds/src/texture_update_3ds.cpp` | new | tiled writes (RGBA8 and LA4) into the texture's linear memory, `GSPGPU_FlushDataCache` of the touched tile rows; LA4 read-back |
| `engine/platforms/fake/src/texture_update_fake.cpp`, `platform_fake.hpp` | new / changed | copies updated; a log of updates (rect, bytes); read from the copies |
| `tools/nnh/src/remote/script_parser.cpp`, `script.hpp`, `script_runner*.cpp` | changed | `expect-same-picture A B` |
| `tests/text_cache/test_span_alloc.cpp`, `test_strip_packer.cpp`, `test_capacity.cpp`, `test_line_strips.cpp`, `test_compose.cpp` | new | pure parts |
| `tests/text_cache/test_text_cache.cpp`, `test_cache_draw.cpp`, `test_cache_follow.cpp`, `test_cache_pixels.cpp`, `raster2d_fixture.hpp` | new | integration on the fake platform; a test-side 2D compositor over the fake's draw log and texture copies (8-bit blending, nearest) for AC-2's unit form |
| `tests/gfx/test_texture_pixels.cpp`, `tests/platform_conformance/…` | new / changed | AC-8; the contract functions on every platform |
| `tools/nnh/tests/test_script_parser.cpp`, `test_script_runner*.cpp` | changed | the new line |
| `examples/text/` (`cached_*.cpp`, `tests/cached.nnhs`, `tests/cached_bench.nnhs`) | new / changed | AC-2, AC-9, AC-10: the case table drawn by glyphs and cached, the HUD bench |
| `examples/pixels/` (`main.cpp`, `twinkle.cpp`, `minimap.cpp`, `tests/check.nnhs`, `tests/bench.nnhs`) | new | AC-8, AC-9, AC-10, Q9 spike |

### Data and memory

- Block (tag `text_cache`, one `mem::alloc`): records 40 B × `entries`, strips 16 B × `lines`, shelves 32 × pages ×
  (8 B + 16 spans × 4 B), text bytes, scratch `page_size × 64` B, the Debug ring 64 × 4 B. Defaults: 2 560 + 2 048
  + 2 304 + 2 048 + 16 384 + 256 ≈ 25.6 KB. (If the scratch is too large the plan's fallback is 32 rows with lines
  taller than that composed in bands.)
- Pages: `page_size²` bytes each, Linear, tag `text_cache` (the PC holds RGBA and accounts the console's bytes, D4).
- Created textures: `w × h × 4`, Linear, tag `textures`, one `max_textures` slot each.
- PC only: a coverage copy per alpha texture (fonts' pages and the cache's), for `texture_read_alpha`.
- Time (targets, AC-10; console 2026-12-09: a gain of 1.97 ms a frame, caching 200 characters 3.767 ms): a cached HUD of ~200 characters ≥ 1 ms cheaper a frame than glyphs; a draw
  is ~5 field writes per line and layer; composing costs one read and one write per glyph texel plus one upload per
  strip.

### Platform work

- **pc**: `texture_update` (SDL_UpdateTexture of the rectangle; coverage expanded to white RGBA row by row in a stack
  buffer; the CPU rasteriser's texel copy, if read already, updated in the same rectangle); `texture_read_alpha`
  from the kept coverage copy.
- **3ds**: `texture_update` writes 8 × 8 tiles in Morton order into `C3D_Tex::data` (RGBA8 as `texture_3ds.cpp`
  converts: ABGR order; LA4 as `texture_alpha_3ds.cpp`: `0xF0 | v / 17`), then `GSPGPU_FlushDataCache` of the tile rows
  touched; `texture_read_alpha` reads the nibble back (× 17). Linear memory (Q9); the spike measures it.
- **fake**: copies updated; `updates()` log (handle, rect, bytes); `texture_read_alpha` from the copies.

### Part B design (later)

- **UI labels (FR-12, AC-7):** `Ui::set_text_cache(TextCache*)`; `ui_text_seam.cpp` adds an entry per label whose
  text is not revealing (keyed by widget handle) and draws it through `TextCache::draw`; a label's text change is a
  `set`; a revealing label draws by glyphs. The UI's self-check `30400DA6` and screenshots must stay equal.
- **Font roles:** `CacheText` gains a font role resolved through `TextCacheDesc::font_resolver` at each compose, so a
  language that swaps role fonts redraws with the new font.
- **Colour fonts:** RGBA pages (`texture_create_rgba`) for entries in a pre-coloured font, colours fixed at add.
- **VRAM pages** only if the Q9 spike shows linear-memory pages cost GPU time.

## Test strategy

| Requirement | Verified by |
|-------------|-------------|
| FR-1 | `test_text_cache.cpp`: create with bad descs → InvalidArgument; the allocation counter reads one block + pages, then 0 over 600 frames of draws, sets and releases; two caches with the same text hold two entries; a bound cache is empty after its scene's `on_exit`, the other keeps its entries (AC-12) |
| FR-2 | `test_line_strips.cpp`: strips of a text equal the union of the glyph rectangles `draw_text` records (fake log), for the built-in font, a baked fixture font, a BMFont, CJK, wrap, max_lines with the ellipsis; `test_text_cache.cpp`: `composed_glyphs` counts once per add |
| FR-3 | `test_cache_draw.cpp`: a three-line text of 94 characters records 3 quads, `draw_text` 94; alignment, layer, camera and `ignore_camera` as `draw_text`'s (compared field by field with the glyph commands' line origins) (AC-1) |
| FR-4 | `test_cache_pixels.cpp` (raster2d fixture): the case table (built-in, fixture font, BMFont, CJK, scales 1–4, shadow, outline, three alignments, wrapped, `ignore_camera`, camera at zoom 1) drawn by glyphs and cached: equal outside the overlap mask, mask empty for the built-in font; zoom 2 reported; `examples/text` `cached.nnhs` `expect-same-picture` in the simulator (PASS) and on the console (pending) (AC-2) |
| FR-5 | `test_cache_pixels.cpp`: one entry drawn in two colours and at half alpha equals `draw_text` with those values; `composed_glyphs` unchanged by the draws (AC-2) |
| FR-6 | `test_cache_follow.cpp`: a keyed entry after a language switch (a loc fixture) shows the new text on the next frame's draw; a font reload (spec 031 fixture) composes it again; a borrowed entry changes only on `refresh`; `set` in place when it fits (same strips) and elsewhere when not; `examples/reload` check still PASS (AC-3) |
| FR-7 | `test_text_cache.cpp`: a cache too small: every text still recorded (glyph commands for the fallen back ones), `fallbacks` matches; one log line, in the next frame, whose capacities make a second run fall back 0 times (AC-4); a colour font and a box at scale 2 fall back with their reasons |
| FR-8 | `test_text_cache.cpp`: a released handle draws nothing and asserts (Debug); `valid` false; its span reused from the next frame by an entry of the same size, not in the same frame (AC-4) |
| FR-9 | `test_cache_draw.cpp`: six lines, `first_line = 2`, `line_count = 2` → 2 quads at line 0's position; `max_chars ≥ 0` → glyph commands (AC-5) |
| FR-10 | `test_text_cache.cpp`: pages through `texture_create_alpha` (fake counter), sizes power of two, `memory::stats` tag `text_cache` = block + pages (AC-6) |
| FR-11 | `test_text_cache.cpp`: `quads_last_frame` and `glyphs_last_frame` equal AC-1's counts (AC-6) |
| FR-12 | part B: `examples/ui` with a cache attached, the same screenshots and `30400DA6` (AC-7) |
| FR-13 | `test_texture_pixels.cpp`: a 16 × 16 texture's pixels reach the platform; 12 × 16 and 2048 × 8 → InvalidArgument; one past `max_textures` → LimitReached; before init → Unsupported (AC-8) |
| FR-14 | `test_texture_pixels.cpp`: a 4 × 4 update passes exactly those pixels (fake log and copy, pitch honoured); an update between frames calls `finish_frames` once and counts a wait, inside a frame none; `examples/pixels` `check.nnhs`: the frame's picture shows the update for a 2D draw recorded before it and on a 3D material probe (simulator PASS, console pending) (AC-8) |
| FR-15 | `test_texture_pixels.cpp`: outside rectangle, loaded texture, stale handle, null pixels, fractional rectangle: assert in Debug, nothing in Release (the Release preset's test) (AC-8) |
| FR-16 | the goldens and screenshots of `examples/text`, `sprites`, `ui` unchanged; a test that a program using neither links neither (`nm` check in a ctest, as `dialogue_queue_only_links_no_drawing`: `hello` has no `text_cache`/`texture_update` symbols); allocation counter 0 over 600 frames (AC-12) |
| AC-10 | `examples/text` `cached_bench.nnhs` and `examples/pixels` `bench.nnhs` on the Old 3DS XL (PASS, 2026-12-08/09): glyph vs cached HUD frame time, caching 200 characters, an 8 × 8 update per frame, a 64 × 64 once; numbers into the docs with the bench case and date (spec 038 FR-16's rule) |

## Risks and alternatives

- **Equality for game fonts with overlaps** (Q4): the order of layers differs only in the overlap mask; if the
  maintainer wants identical pictures there too, the alternative is a per-character composite into RGBA with the
  colours fixed at add (losing colour at the draw). Recorded in the spec's "For the maintainer".
- **The GPU wait between frames** costs the overlap of CPU and GPU once per scene change that writes pixels; if the
  console shows it matters, an alternative (writes to free spans need no wait: quarantined spans are never sampled
  by the frame in flight) can skip it for new entries. Measured first.
- **3DS cache flush**: flushing the touched tile rows of a large page each compose may cost more than expected; the
  bench measures it, and composing several entries before one flush (a batch at the end of `add` calls in a frame)
  is the fallback.
- **PC coverage copies** add memory only in the simulator (fonts' pages are a few hundred KB at most).
- **`TextOptions` reused at the draw** means a shape mismatch is a Debug assert, not a compile error; a separate
  options struct was rejected to keep "switching a label over" a one-word change.
- Rejected: a draw target or retained screen (Q1), automatic caching (Q3), build-time baking (Q2), RGBA pages for
  every text (4× memory, colours fixed), caching at every scale (s² memory), eviction when full (hidden cost; FR-7
  falls back instead).

## Stage 0 results (2026-12-08)

- `ctest --preset pc-debug`: 417 tests, all passed (the first run hit the background job's time limit near its end; the
  11 tests it cut were run again and passed). `ctest --preset pc-release` (with stage 1's code already in): every earlier
  test passed; only the new `test_texture_pixels` cases (a fake-handle guess, fixed) and `docs_tool_tests` (the two new
  headers not yet classified) failed.
- 3DS release sizes at the spec 041 state (`arm-none-eabi-size`): `hello.elf` text 202 460, data 29 784, bss 106 104;
  `text.elf` text 222 568, data 29 784, bss 106 616.
- `examples/text` has no self-check sum; its screenshot is the baseline (`TEXT_SHOT` unchanged, stage 5).

## Stage refinements (found while building)

- **Stage 1:** the update stats count since the program started (no hook resets them at `init()`). The fake platform
  records `last_rgba_texture` (its handles count up across tests). The PC keeps each coverage texture's bytes as a
  property (`texture_coverage_pc.hpp`), so `texture_read_alpha` is exact and `texture_update` tells coverage from RGBA.
- **Stage 2:** the overlap mask lives in the tests' compositor (`tests/text_cache/raster2d_fixture.hpp`), not in
  `compose.cpp`: only the pixel tests need it. The capacity replay is a `CapacityReplay` fed strip by strip (no array of
  sizes: the live strips are walked in place); it places strips page by page exactly as the packer does without frees.
  Line strips come from `for_each_text_line` (the wrapper, also for unwrapped text) and a second walk per line composes.
- **Stage 3:** a hollow box falls back at **every** scale (draw_text draws it as rectangle outlines, which the platform
  may blend differently from a sprite). A released font is its own fallback reason (`Font`). Strip-record shortage
  (`lines`) falls back like a full page and its sizes join the FR-7 replay. Lines taller than the 64-row scratch are
  composed in bands. A window drawn over an entry added with `max_lines` draws with glyphs (a window ignores
  `max_lines`, so its lines differ from the entry's).
- **Memory tags:** `mem::kMaxTags` 32 → 48. With `text_cache` the unit tests' process registered more than 31 tags, so
  later tags were counted as "other" (the pool and cache tag tests failed depending on the link order); a game using
  many modules and its own tags would meet the same limit.

## Part A results (2026-12-08)

- `ctest --preset pc-debug`: 421 tests passed (one disabled by design). `ctest --preset pc-release`: every test passed
  after one fix — a line-strips test added a font after loading another, which restarts the engine with a font still
  alive; Release settles that font's accounting only when the path is loaded again, so a later font-tag test saw it
  (the test now adds every font first). `nnh_tests` passes in both link orders in both presets.
- `scripts/vm_check.sh fast` (Linux, GCC 13, ASan/UBSan): 4613 unit, 418 `nnh`, 333 `nnh-assetc` tests, 0 failures.
  No new fuzz target (the cache parses nothing).
- 3DS: `3ds-release` and `3ds-dev` build without a warning. `hello.elf` text 202 540 (+80: the GPU wait in `app.cpp`),
  bss 106 360 (+256: 16 more memory tags); the `hello_links_no_text_cache_or_texture_update` ctest passes (Release PC).
  `text.elf` grew (text 260 076) with its cached page, fonts and the cache.
- Simulator: `examples/text` `cached.nnhs` PASS (two pairs of glyph/cached frames, the same pictures on both screens;
  sum `E3F6CE03`), `cached_bench.nnhs` PASS (pc-debug: caching 200 characters 47 ms, the gain a frame 0.02 ms: the PC
  says nothing about the console); `examples/pixels` `check.nnhs` PASS (self-check `FBD3587B`), its mutation (the late
  update writing the other pattern) fails with 11 755 pixels; `bench.nnhs` PASS. Manual mutations of the GPU wait, the
  shadow offset, the overlap rule, the in-place fit and the span reset each fail a test; the quarantine's same-frame
  guard is equivalent code (a cache's first call of a frame comes before any release in it).
- An outlined word in a game font differs from `draw_text` where neighbouring outlines overlap (20 pixels for
  "OUTLINE" at 24 px with a 2-pixel outline): FR-4's allowed difference; the example's case spaces the letters.
- `scripts/check_release_strings.sh` flags `dev_pause.hpp` in every 3DS release `.elf`, also with spec 041's
  `app.cpp` (pre-existing, not this spec's; a file name in the debug line table).

## Stage 7 results (2026-12-08)

[Independent review](../../docs/reviews/2026-12-08-spec-039.md): no blockers; eight should-fix findings fixed test-first
(the queries `line_count`/`size`/`text` follow the frame before reading a keyed text; `cached.nnhs`'s `fail-on` matches
the fallback log; the PC's coverage copy is required; both platforms stay inside the texture; `expect-same-picture`
refuses one picture twice and a reshot name; the pixels check updates a sub-rectangle with a pitch over three rows of
tiles; the HUD bench judges the 1 ms gain on the console). `ctest` pc-debug 421 and pc-release 366 passed; 3DS presets
without a warning; `vm_check.sh final` passed (4614 unit tests on GCC 13/14, 32-bit and ASan).

## Constitution Check (after design)

Unchanged from the check before design. The contract gains two functions, declared last in `video.hpp`; every
platform implements them in its own object file, so a game that never changes a texture or caches a text links
neither. The stable headers are untouched; the two new headers are experimental (`docs/api/stability.md`).
