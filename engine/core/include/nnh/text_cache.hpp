#pragma once
/// @file nnh/text_cache.hpp
/// Experimental in 1.x (docs/api/stability.md): names and behaviour may change in a minor release.
/// Cached text (spec 039, decision D68): a piece of text kept as coverage in pages the engine made once, drawn as one
/// quad per line (and per layer: shadow, outline, glyphs) with the pixels gfx::draw_text gives. For labels, captions and
/// a dialogue box's lines that stay on screen for many frames; a score or a timer that changes every frame stays with
/// draw_text. See docs/api/text-cache.md.
/// @code
/// nnh::TextCache hud = nnh::TextCache::create().value();          // a ~32 KB block + one 256 × 256 page (64 KB)
/// nnh::CachedText title = hud.add("SHIELD", {.scale = 2, .shadow = true}); // composed now (load time)
/// // ... every frame:
/// hud.draw(nnh::Screen::Bottom, title, {8, 8}, {.color = nnh::colors::yellow, .scale = 2, .shadow = true});
/// @endcode

#include <cstddef>
#include <cstdint>

#include "nnh/detail/name_hash.hpp"
#include "nnh/detail/small_function.hpp"
#include "nnh/gfx.hpp"
#include "nnh/result.hpp"

namespace nnh {

class Scene;

namespace detail {
struct TextCacheBlock;
}

/// An entry's text: a copy into the cache's text bytes (a string converts to one), a pointer the game keeps alive while
/// the entry lives (refresh() after changing it), or a key the cache's resolver turns into text (again after a language
/// switch or a string reload).
class CacheText {
public:
    enum class Kind : std::uint8_t { None, Copy, Borrow, Key };
    constexpr CacheText() = default;
    // NOLINTNEXTLINE(google-explicit-constructor): implicit on purpose, `add("SHIELD")` copies.
    constexpr CacheText(const char* utf8) : kind_(utf8 != nullptr ? Kind::Copy : Kind::None), text_(utf8) {}
    static constexpr CacheText copy(const char* utf8) { return CacheText(utf8); }
    static constexpr CacheText borrow(const char* utf8) {
        CacheText t(utf8);
        if (utf8 != nullptr) t.kind_ = Kind::Borrow;
        return t;
    }
    static constexpr CacheText key(std::uint32_t key) {
        CacheText t;
        t.kind_ = Kind::Key;
        t.key_ = key;
        return t;
    }
    /// A key named by a string: FNV-1a 32 of the name (as localization keys).
    static constexpr CacheText name(const char* name) { return key(detail::fnv1a32(name)); }

    constexpr Kind kind() const { return kind_; }
    constexpr const char* text() const { return text_; }     ///< Copy, Borrow
    constexpr std::uint32_t key_value() const { return key_; } ///< Key

private:
    Kind kind_ = Kind::None;
    const char* text_ = nullptr;
    std::uint32_t key_ = 0;
};

/// The text of a key; it must stay valid until the next language switch or string reload. null or no resolver: "".
/// Captures: 16 bytes, trivially copyable (a pointer, `this`).
using TextCacheResolver = detail::SmallFunction<const char*(std::uint32_t key)>;

/// A cached text (FR-2): a 16-bit slot and a 16-bit generation; {} = none. A value; stale after release() or clear().
struct CachedText {
    std::uint32_t bits = 0;
    constexpr bool empty() const { return bits == 0; }
};

/// A cache's capacities (FR-1). The defaults hold on an Old 3DS whatever the console run measures: ~32 KB of block and
/// one 256 × 256 page (64 KB of linear memory on the console).
struct TextCacheDesc {
    int entries = 64;      ///< live entries (1..4096): going past asserts (Debug/Development), {} in Release
    int lines = 128;       ///< strips: a line takes one, two with an outline (1..16384); full: entries draw with glyphs
    int text_bytes = 2048; ///< copied texts, NULs included (0..1 MiB): going past asserts, {} in Release
    int pages = 1;         ///< coverage pages (1..16), each one slot of AppConfig::gfx.max_textures
    int page_size = 256;   ///< a page's side: a power of two from 64 to 1024 (page_size² bytes on the console)
    TextCacheResolver resolver{}; ///< for keyed texts
};

/// Numbers a developer can read (FR-11).
struct TextCacheStats {
    int entries = 0, max_entries = 0;
    int lines = 0, max_lines = 0;              ///< strips in use / capacity
    int text_bytes = 0, max_text_bytes = 0;    ///< copied texts' bytes in use / capacity
    std::size_t page_area_used = 0;            ///< texels on the pages' shelves in use
    std::size_t page_area = 0;                 ///< texels of every page
    std::size_t bytes = 0;                     ///< the block and the pages (as the console counts them)
    int fallbacks = 0;          ///< live entries drawing with glyphs (pixels full, a colour font, a hollow box, a stale font)
    int fallbacks_total = 0;    ///< entries that fell back since create()
    int quads_last_frame = 0;   ///< sprite commands the cached draws of the last frame that drew recorded
    int glyphs_last_frame = 0;  ///< glyph commands draw_text would have recorded for them
    int composed_glyphs = 0;    ///< glyphs composed into pages since create() (once per add, set or redraw)
    int gpu_waits = 0;          ///< writes between two frames that waited for the GPU first
    /// What would have been enough so far (the numbers the FR-7 log names): high-water marks and the pages a replay of
    /// every strip asked for needs (17 = more than 16, or a strip wider or taller than a page).
    int needed_entries = 0, needed_lines = 0, needed_text_bytes = 0, needed_pages = 0;
};

/// A text cache (FR-1): one block of memory (tag `text_cache`) and `pages` coverage textures made by create(); nothing
/// is allocated after that. Move-only; destroying it releases its pages (after the GPU is done with them) and unbinds it.
class TextCache {
public:
    /// Errors: InvalidArgument (a capacity out of range), Unsupported (before nnh::init()), LimitReached (no texture
    /// slot for a page), OutOfMemory.
    static Result<TextCache> create(const TextCacheDesc& desc = {});

    TextCache() = default;
    ~TextCache();
    TextCache(TextCache&& other) noexcept;
    TextCache& operator=(TextCache&& other) noexcept;
    TextCache(const TextCache&) = delete;
    TextCache& operator=(const TextCache&) = delete;

    /// Lays `text` out as draw_text would with `shape`'s font, scale, wrap_width, max_lines, shadow and outline (its
    /// outline_color.a > 0); its colours, alignment, layer and camera are the draw's. Composes its glyphs into the pages
    /// now (load time is the intended place; the cost is a read and a write per glyph texel and one upload per line). No
    /// record or text bytes left: an assert (Debug/Development), {} (Release). No page room, a pre-coloured font or a
    /// missing character drawn as a hollow box: a valid entry that draws with glyphs, counted and logged once (FR-7).
    /// Allowed where update_texture() is (between two frames it waits for the GPU first).
    CachedText add(CacheText text, const TextOptions& shape = {});
    /// A new text for an entry, same shape (FR-6): composed again, in place when each new line fits its old strip.
    void set(CachedText entry, CacheText text);
    /// A borrowed text changed: compose it again (keys: resolved again).
    void refresh(CachedText entry);
    /// FR-8: the handle goes stale now; its page space is reused from the next frame.
    void release(CachedText entry);
    /// Every entry (their handles go stale).
    void clear();
    bool valid(CachedText entry) const;
    /// line_count, size and text are calls of the frame too: a language switch or a reload is followed first.
    int line_count(CachedText entry) const; ///< its wrapped lines (0 for a stale handle)
    Vec2 size(CachedText entry) const;      ///< gfx::measure_text of its text and shape ({} for a stale handle)
    const char* text(CachedText entry) const; ///< its text as drawn ("" for a stale handle)

    /// Records the entry like gfx::draw_text(screen, position, text, options) (FR-3 – FR-5, FR-9): one sprite per line
    /// and layer (shadow, outline, glyphs) with `options`' colours, alignment, layer, ignore_camera, first_line and
    /// line_count. Its shape fields must equal the entry's (an assert in Debug/Development). max_chars ≥ 0 (a line coming
    /// in), or a window on an entry added with max_lines, draws with glyphs. An entry that fell back draws with glyphs. A
    /// stale handle draws nothing and asserts (FR-8). Only inside a frame. No allocation.
    void draw(Screen screen, CachedText entry, Vec2 position, const TextOptions& options = {});

    void set_resolver(TextCacheResolver resolver);
    /// Keyed entries resolved and composed again now (the engine also does it, at the cache's first call of a frame,
    /// after a language switch or a string reload; after a font reload, entries in game fonts too).
    void text_changed();

    /// D30: cleared right after the scene's on_exit(). One scene at a time.
    void bind(Scene& scene);
    void unbind();

    TextCacheStats stats() const;
    bool valid() const { return block_ != nullptr; }

private:
    detail::TextCacheBlock* block_ = nullptr;
};

} // namespace nnh
