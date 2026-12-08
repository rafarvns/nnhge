#pragma once
// A text cache's block (spec 039 D68; plan "Data and memory"): a header (capacities, pages, the packer, counters, the
// scene attachment), then the entry records, the strip records, the packer's shelves and spans, the text bytes' spans
// and bytes, the composition scratch (page_size × kScratchRows) and the ring of strip sizes that didn't fit (the FR-7
// replay). One allocation (tag `text_cache`). Internal.

#include <cstdint>

#include "nnh/log.hpp"
#include "nnh/memory.hpp"
#include "nnh/text_cache.hpp"
#include "scene/scene_attachments.hpp"
#include "text_cache/capacity.hpp"
#include "text_cache/span_alloc.hpp"
#include "text_cache/strip_packer.hpp"

NNH_LOG_CHANNEL_EXTERN(text_cache);
namespace nnh {
NNH_MEM_TAG_EXTERN(text_cache);
}

namespace nnh::detail {

inline constexpr int kScratchRows = 64;   ///< rows composed per upload (taller lines go in bands)
inline constexpr int kTextSpans = 64;     ///< free spans of the text bytes
inline constexpr int kFailedRing = 64;    ///< strip sizes that didn't fit, kept for the FR-7 replay
inline constexpr std::int32_t kNoStrip = -1;

/// Why an entry draws with glyphs (FR-7).
enum class Fallback : std::uint8_t { None, Pages, Lines, Wide, Colour, Box, Font };

struct EntryRecord {
    const char* text = nullptr;        ///< as drawn: in the text bytes (Copy), the game's (Borrow), resolved (Key)
    std::uint32_t key = 0;
    std::uint32_t font = 0;            ///< FontRef id
    std::int32_t copy_at = -1;         ///< Copy: offset in the text bytes
    std::int32_t copy_bytes = 0;
    std::int32_t first_strip = kNoStrip;
    std::int32_t wrap_width = 0;
    std::int16_t max_lines = 0;
    std::int16_t lines = 0;            ///< wrapped lines
    std::int16_t line_height = 10;     ///< the face's, at scale 1
    std::int16_t wanted = 0;           ///< strips its text needs (FR-7: what would have been enough)
    std::uint16_t generation = 1;
    std::uint8_t scale = 1;            ///< clamped 1..8
    CacheText::Kind kind = CacheText::Kind::None;
    Fallback fallback = Fallback::None;
    bool live = false;
    bool shadow = false;
    bool outline = false;
};

struct StripRecord {
    std::int32_t next = kNoStrip; ///< the entry's next strip; on the free and quarantine lists, the next there
    std::uint32_t released = 0;   ///< quarantine: the frame it was released in
    std::uint16_t x = 0, y = 0;   ///< on its page
    std::uint16_t w = 0, h = 0;
    std::uint16_t span_w = 0;     ///< columns taken on its shelf (w, or more after a set() in place)
    std::uint16_t cls = 0;        ///< its shelf's height class
    std::int16_t ox = 0, oy = 0;  ///< its top-left from the line's top-left, scale 1
    std::int16_t line = 0;
    std::int16_t line_width = 0;
    std::uint16_t pieces = 0;     ///< glyphs it holds
    std::uint8_t page = 0;
    std::uint8_t shelf = 0;
    std::uint8_t layer = 0;       ///< kLayerGlyph, kLayerOutline
};

struct TextCacheBlock {
    // capacities
    int max_entries = 0;
    int max_strips = 0;
    int max_text_bytes = 0;
    int pages = 0;
    int page_size = 0;
    std::size_t block_bytes = 0;
    TextCacheResolver resolver{};
    // storage (in the block)
    EntryRecord* entries = nullptr;
    StripRecord* strips = nullptr;
    char* text = nullptr;
    std::uint8_t* scratch = nullptr; ///< page_size × kScratchRows
    StripSize* failed = nullptr;     ///< kFailedRing
    StripPacker packer;
    SpanAlloc text_spans;
    // pages
    int page_slot[kMaxCachePages] = {};
    std::uint32_t page_generation[kMaxCachePages] = {};
    // lists
    std::int32_t free_strips = kNoStrip;
    std::int32_t quarantine = kNoStrip;
    int strips_used = 0;
    int strips_wanted = 0;         ///< strips the live entries' texts need (FR-7)
    int entries_used = 0;
    // the frame
    std::uint64_t frame_seen = ~std::uint64_t{0};
    std::uint32_t strings_seen = 0;
    std::uint32_t fonts_seen = 0;
    int quads_frame = 0, glyphs_frame = 0;
    // stats
    TextCacheStats stats{};
    int failed_count = 0;          ///< strips in `failed` (the newest kFailedRing)
    int fallbacks_pending = 0;     ///< entries that fell back before the FR-7 log
    Fallback first_reason = Fallback::None;
    std::uint64_t first_fallback_frame = 0;
    bool logged = false;
    // D30
    Scene* scene = nullptr;
    SceneAttachment attachment{};
};

/// FR-8, FR-7: an assert (Debug/Development) with the reason in the log; nothing in Release.
void text_cache_misuse(const char* what);

/// The entry of a handle, or nullptr when stale or empty.
EntryRecord* cache_entry(TextCacheBlock& b, CachedText handle);
inline const EntryRecord* cache_entry(const TextCacheBlock& b, CachedText handle) {
    return cache_entry(const_cast<TextCacheBlock&>(b), handle);
}

/// The cache's first call of a frame (cache_follow.cpp): quarantined strips freed, last frame's counts kept, keys and
/// fonts followed, the FR-7 log. Every public call starts with it.
void cache_follow(TextCacheBlock& b);

/// Lays the entry's text out and composes it (cache_compose.cpp): in place when `in_place` and each new strip fits its
/// old one, else the old strips quarantined and new ones placed; a fallback when the pixels don't fit. Waits for the GPU
/// first when between frames.
void cache_compose(TextCacheBlock& b, EntryRecord& e, bool in_place);
/// The entry's strips to the quarantine list (their spans freed at the first call of a later frame).
void cache_quarantine_strips(TextCacheBlock& b, EntryRecord& e);
/// Counts a fallback (and remembers the first reason for the FR-7 log).
void cache_fell_back(TextCacheBlock& b, EntryRecord& e, Fallback why);

/// Resolves a keyed entry's text (null or no resolver: "").
const char* cache_resolve(const TextCacheBlock& b, std::uint32_t key);

/// The shape an entry was added with, as TextOptions.
TextOptions entry_shape(const EntryRecord& e);

/// Pages a replay of the live entries' strips and the ones that didn't fit needs (FR-7; cache_follow.cpp).
int cache_needed_pages(const TextCacheBlock& b);

/// Clears every entry (cache_entries.cpp; also the scene binding's AfterExit).
void cache_clear(TextCacheBlock& b);
/// D30 (cache_scene.cpp).
void cache_unbind(TextCacheBlock& b);

} // namespace nnh::detail
