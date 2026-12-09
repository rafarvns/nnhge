# text cache — text drawn once, shown as one quad per line

Header: `<nnh/text_cache.hpp>` · Spec: [039](../../specs/039-cached-text-and-dynamic-textures/spec.md) ·
Plan: [039](../../specs/039-cached-text-and-dynamic-textures/plan.md) · Decision: D68
([decisions.md](../architecture/decisions.md)) · Example: [`examples/text`](../../examples/text/main.cpp) (`TEXT_DEMO=cached`)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): names and behaviour may change in a minor
release. `gfx::draw_text` and `TextOptions` ([text.md](text.md)) are unchanged; a cached draw takes the same options.

`gfx::draw_text` records one sprite per character, every frame. On the Old 3DS each costs about 7 µs, and a HUD of
labels that never change can take 2 ms of a 16.7 ms frame. A **text cache** keeps a piece of text as coverage in pages
it made once and draws it as **one quad per line** (per layer: shadow, outline, glyphs) with the pixels `draw_text`
gives.

```cpp
#include <nnh/text_cache.hpp>

nnh::TextCache hud = nnh::TextCache::create().value();             // ~32 KB block + one 256 × 256 page (64 KB)
nnh::CachedText shield = hud.add("SHIELD", {.scale = 2, .shadow = true}); // laid out and composed now
// every frame:
hud.draw(nnh::Screen::Bottom, shield, {8, 8}, {.color = nnh::colors::yellow, .scale = 2, .shadow = true});
nnh::gfx::draw_text(nnh::Screen::Bottom, {8, 30}, score_text, {.scale = 2}); // what changes every frame: glyphs
```

**Rule of thumb:** cache what stays on screen for many frames (labels, captions, menu items, a dialogue box's whole
lines); draw with glyphs what changes every frame (a score, a timer, the line coming in letter by letter).

## A cache

`TextCache::create(desc)` makes one block (tag `text_cache`) and `pages` coverage textures, and allocates nothing after
that. Its capacities are the game's:

| `TextCacheDesc` | Default | Meaning |
|---|---|---|
| `entries` | 64 | live entries, 1..4096. Past it: an assert (Debug/Development), `{}` in Release |
| `lines` | 128 | strips, 1..16384: a line takes one, two with an outline. Full: the entry draws with glyphs |
| `text_bytes` | 2048 | copied texts with their NULs, 0..1 MiB. Past it: an assert, `{}` in Release |
| `pages` | 1 | coverage pages, 1..16, each one slot of `AppConfig::gfx.max_textures` |
| `page_size` | 256 | a page's side, a power of two from 64 to 1024: `page_size²` bytes on the console |
| `resolver` | none | turns a key into text (below) |

Several caches may exist (the HUD's, a menu's); two caches holding the same text hold two entries. `bind(scene)` clears
a cache right after the scene's `on_exit()` (D30). A cache is move-only; destroying it releases its pages once the GPU is
done with them. Memory: the block (about 32 KB on the console at the defaults: 44 B a record, 36 B a strip, 32 shelves of 16 free spans
a page, the text bytes and a `page_size × 64` composition scratch, half of it) and the pages, both under `text_cache`
([memory.md](memory.md)).

## Entries

`add(text, shape)` lays `text` out exactly as `draw_text` would with the shape fields of `TextOptions` — `font`,
`scale`, `wrap_width`, `max_lines`, `shadow`, and whether `outline_color.a > 0` — and composes its glyphs into a page
**now**: a read and a write per glyph texel and one upload per line. Load time is the intended place; between two frames
(a scene's `on_enter`) it first waits for the GPU, as [`update_texture`](texture-pixels.md#changing-pixels) does. It
returns a `CachedText` (a 16-bit slot and a 16-bit generation).

The text is a `CacheText`:

- a **copy** (a string converts to one) into the cache's text bytes;
- `CacheText::borrow(ptr)`: the game keeps it alive and calls `refresh(entry)` after changing it;
- `CacheText::key(k)` / `CacheText::name("menu.start")`: the resolver turns it into text. With the localization module,
  `{.resolver = [](std::uint32_t k) { return nnh::loc::tr(nnh::loc::Key(k)); }}`. Keyed entries follow language
  switches and string reloads by themselves (below).

`set(entry, text)` gives an entry a new text with the same shape: composed again, **in place** when each new line fits
its old strip (draws recorded earlier in the frame then show the new text), elsewhere otherwise. `release(entry)` makes
the handle stale at once; its page space is reused **from the next frame** (a draw recorded earlier in the frame may still
show it). `clear()` releases every entry. `valid`, `line_count`, `size` (`measure_text` of its text and shape) and
`text` answer about an entry.

## Drawing

`draw(screen, entry, position, options)` records the entry like `draw_text(screen, position, text, options)`: one
sprite per line and layer — the shadow (the glyph strip one scaled pixel down-right), the outline, the glyphs — with
`options`' colours, alignment, layer, `ignore_camera`, `first_line` and `line_count`. The shape fields must equal the
entry's (an assert in Debug/Development). Each quad lands where the line's glyphs would: the game's position plus whole
pixels × scale.

- **Colours at the draw.** Pages hold coverage, so one entry draws in any colour and opacity (and shadow and outline
  colour) without being composed again.
- **Pages of a wrapped text** (spec 036's window): `first_line`/`line_count` draw those lines, each still one quad, the
  first where line 0 would be. An entry added with `max_lines` drawn with a window uses glyphs (a window wraps the whole
  text, ignoring `max_lines`).
- **A line coming in** (`max_chars ≥ 0`) draws with glyphs: draw the revealing line with `draw_text` and the finished
  lines from the cache.
- **A stale handle** draws nothing and asserts (Debug/Development).

## The same pixels

For the same text, options and **whole-pixel** position, a cached text and `draw_text` put the same pixels on the
screen, with `ignore_camera` and under a camera at zoom 1 (FR-4, Q10). The built-in font is identical in every case. A
game font may differ only where two characters' pixels overlap (a negative kerning, an outline wider than the advance):
`draw_text` draws the second character's shadow and outline over the first one's glyph; the cache draws every shadow,
then every outline, then every glyph, and two glyphs on one texel combine to a multiple of 17. Under another zoom a
cached line is scaled as a sprite is (the unit tests' compositor finds no difference at zoom 2 for the built-in font, and reports it).
Checked by `tests/text_cache/test_cache_pixels.cpp` and, in the simulator, by `examples/text`'s `tests/cached.nnhs`
(`expect-same-picture`); the same script passed on the Old 3DS XL (2026-12-08: the same picture, sum `E3F6CE03`).

## Full means slower, never missing

An entry whose pixels don't fit — no page room, no strip left, a line wider or taller than a page — or whose text can't be
cached — a pre-coloured font (part B), a missing character drawn as a hollow box, a font released since (below) — is still
valid and **draws with glyphs**, as `draw_text` does. `stats().fallbacks` counts them; Debug and Development builds log
the first ones once, at the cache's first call of the next frame, with what would have been enough:

```
W text_cache 12 texts drew with glyphs (pages full); enough: pages = 3 (page_size 64), lines = 20
```

## Languages and fonts

The engine keeps a counter that localization bumps when a language switch or a string reload takes effect and the font
module bumps when a hot-reloaded font is committed. At its first call of a frame a cache compares it: keyed entries are
resolved and composed again (after a font reload, every entry in a game font too), before anything of that frame is
drawn. An entry keeps the `FontRef` it was added with: a language that changes role fonts needs the game to `set` the
entry again (font roles come in part B). An entry does not keep its font alive: once the font is released, the entry
draws as `draw_text` does with that stale `FontRef` (an assert in Debug/Development, the built-in font in Release) and
counts as a fallback.

`line_count`, `size` and `text` are calls of the frame too: they follow a switch or a reload first, so they never read
the text a switch overwrote. A keyed entry keeps the resolver's pointer, so with the localization module **release or
`clear()` keyed entries before `loc::stop()`** (it frees the strings), as with any text a resolver gave.

## Numbers

`stats()`: entries, strips and text bytes used and their capacities; `page_area_used`/`page_area` (texels);
`bytes` (block and pages, as the console counts them); `fallbacks` (now) and `fallbacks_total`; `quads_last_frame`
against `glyphs_last_frame` (what `draw_text` would have recorded for the same draws); `composed_glyphs` (once per
`add`, `set` or redraw); `gpu_waits`; and the `needed_*` capacities the FR-7 log names.

Measured costs on the Old 3DS XL (AC-10; Development build, 2026-12-09), from `examples/text` `tests/cached_bench.nnhs`
(the HUD of ~200 static and 20 changing characters, 600 frames by glyphs and 600 cached):

| Bench line | Glyphs | Cached |
|------------|--------|--------|
| record, per frame | 0.4851 ms | 0.1557 ms |
| submit, per frame | 1.8761 ms | 0.2328 ms |
| late frames of 600 | 4 | 0 |

The cache gives back **1.97 ms a frame** (`gain 1.9727 ms a frame`; the bench's budget is the spec's target, 1 ms or
more). Caching the 200 characters at load took 3.767 ms. The first game had measured about 7 µs a glyph quad and 1.00
to 1.50 ms given back for about 175 fewer quads.
