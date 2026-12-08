// Text caches (nnh/text_cache.hpp; spec 039 FR-1, FR-10, FR-11, D68): create (one block, the pages through
// texture_from_page as font pages are made), destroy, moves, the queries and the stats.

#include <cstring>
#include <new>

#include "gfx/gfx_state.hpp"
#include "nnh/app.hpp"
#include "gfx/texture_alpha.hpp"
#include "nnh/assert.hpp"
#include "text/text_epoch.hpp"
#include "text_cache/cache_block.hpp"

NNH_LOG_CHANNEL(text_cache);
namespace nnh {
NNH_MEM_TAG(text_cache);
}

namespace nnh {
namespace detail {

void text_cache_misuse([[maybe_unused]] const char* what) {
    NNH_LOG_ERROR(text_cache, "%s", what);
    NNH_ASSERT(false, "%s", what);
}

EntryRecord* cache_entry(TextCacheBlock& b, CachedText handle) {
    const int slot = static_cast<int>(handle.bits & 0xFFFFu) - 1;
    const auto generation = static_cast<std::uint16_t>(handle.bits >> 16);
    if (slot < 0 || slot >= b.max_entries) return nullptr;
    EntryRecord& e = b.entries[slot];
    return e.live && e.generation == generation ? &e : nullptr;
}

namespace {

constexpr int kMaxEntries = 4096;
constexpr int kMaxStrips = 16384;
constexpr int kMaxTextBytes = 1 << 20;

std::size_t align16(std::size_t n) { return (n + 15u) & ~std::size_t{15}; }

Error check_desc(const TextCacheDesc& d) {
    const auto bad = [](const char* what, int value, const char* range) {
        return Error::make(ErrorCode::InvalidArgument, "text cache %s %d: must be %s", what, value, range);
    };
    if (d.entries < 1 || d.entries > kMaxEntries) return bad("entries", d.entries, "1..4096");
    if (d.lines < 1 || d.lines > kMaxStrips) return bad("lines", d.lines, "1..16384");
    if (d.text_bytes < 0 || d.text_bytes > kMaxTextBytes) return bad("text_bytes", d.text_bytes, "0..1048576");
    if (d.pages < 1 || d.pages > kMaxCachePages) return bad("pages", d.pages, "1..16");
    const bool pow2 = d.page_size >= 64 && d.page_size <= 1024 && (d.page_size & (d.page_size - 1)) == 0;
    if (!pow2) return bad("page_size", d.page_size, "a power of two from 64 to 1024");
    return Error{ErrorCode::None, {}};
}

/// The pages: coverage textures of zeros, as font pages are made. @return the error, or None.
Error make_pages(TextCacheBlock& b) {
    const std::size_t texels = static_cast<std::size_t>(b.page_size) * static_cast<std::size_t>(b.page_size);
    auto* zeros = static_cast<std::uint8_t*>(mem::alloc(MemRegion::Heap, NNH_MEM_TAG_REF(text_cache), texels));
    if (zeros == nullptr) return Error::make(ErrorCode::OutOfMemory, "text cache: no memory to make a page");
    std::memset(zeros, 0, texels);
    Error e{ErrorCode::None, {}};
    for (int p = 0; p < b.pages && e.code == ErrorCode::None; ++p) {
        const int slot = texture_from_page(zeros, b.page_size, b.page_size, false, NNH_MEM_TAG_REF(text_cache),
                                           b.page_generation[p]);
        b.page_slot[p] = slot;
        if (slot == -2) e = Error::make(ErrorCode::LimitReached, "text cache: no texture slot for page %d (max_textures)", p);
        if (slot == -1) e = Error::make(ErrorCode::OutOfMemory, "text cache: no GPU memory for page %d", p);
    }
    mem::free(zeros);
    return e;
}

void release_pages(TextCacheBlock& b) {
    for (int p = 0; p < b.pages; ++p)
        if (b.page_slot[p] >= 0) texture_release_page(b.page_slot[p], b.page_generation[p], NNH_MEM_TAG_REF(text_cache));
}

} // namespace
} // namespace detail

Result<TextCache> TextCache::create(const TextCacheDesc& desc) {
    using namespace detail;
    if (!gfx_state().ready) return Error::make(ErrorCode::Unsupported, "TextCache::create before nnh::init()");
    const Error bad = check_desc(desc);
    if (bad.code != ErrorCode::None) return bad;
    const std::size_t header = align16(sizeof(TextCacheBlock));
    const std::size_t entries = align16(sizeof(EntryRecord) * static_cast<std::size_t>(desc.entries));
    const std::size_t strips = align16(sizeof(StripRecord) * static_cast<std::size_t>(desc.lines));
    const std::size_t shelves = align16(sizeof(Shelf) * static_cast<std::size_t>(StripPacker::shelf_count(desc.pages)));
    const std::size_t spans = align16(sizeof(Span) * static_cast<std::size_t>(StripPacker::span_count(desc.pages) + kTextSpans));
    const std::size_t failed = align16(sizeof(StripSize) * kFailedRing);
    const std::size_t scratch = static_cast<std::size_t>(desc.page_size) * kScratchRows;
    const std::size_t bytes = header + entries + strips + shelves + spans + failed + scratch + static_cast<std::size_t>(desc.text_bytes);
    constexpr std::size_t align = alignof(TextCacheBlock) > 8 ? alignof(TextCacheBlock) : 8; // the resolver's storage
    auto* raw = static_cast<unsigned char*>(mem::alloc(MemRegion::Heap, NNH_MEM_TAG_REF(text_cache), bytes, align));
    if (raw == nullptr) return Error::make(ErrorCode::OutOfMemory, "text cache: no memory for its block (%zu bytes)", bytes);
    auto* b = ::new (raw) TextCacheBlock{};
    unsigned char* at = raw + header;
    b->entries = reinterpret_cast<EntryRecord*>(at), at += entries;
    b->strips = reinterpret_cast<StripRecord*>(at), at += strips;
    auto* shelf_storage = reinterpret_cast<Shelf*>(at);
    at += shelves;
    auto* span_storage = reinterpret_cast<Span*>(at);
    at += spans;
    b->failed = reinterpret_cast<StripSize*>(at), at += failed;
    b->scratch = at, at += scratch;
    b->text = reinterpret_cast<char*>(at);
    for (int i = 0; i < desc.entries; ++i) ::new (&b->entries[i]) EntryRecord{};
    for (int i = 0; i < desc.lines; ++i) ::new (&b->strips[i]) StripRecord{i + 1 < desc.lines ? i + 1 : kNoStrip};
    for (int i = 0; i < StripPacker::shelf_count(desc.pages); ++i) ::new (&shelf_storage[i]) Shelf{};
    b->free_strips = 0;
    b->max_entries = desc.entries, b->max_strips = desc.lines, b->max_text_bytes = desc.text_bytes;
    b->pages = desc.pages, b->page_size = desc.page_size, b->block_bytes = bytes;
    b->resolver = desc.resolver;
    b->packer.reset(shelf_storage, span_storage, desc.pages, desc.page_size);
    b->text_spans.reset(span_storage + StripPacker::span_count(desc.pages), kTextSpans, desc.text_bytes);
    b->strings_seen = g_text_epoch.strings, b->fonts_seen = g_text_epoch.fonts;
    for (int& slot : b->page_slot) slot = -1;
    const Error pages = make_pages(*b);
    if (pages.code != ErrorCode::None) {
        release_pages(*b);
        b->~TextCacheBlock();
        mem::free(raw);
        return pages;
    }
    TextCache cache;
    cache.block_ = b;
    return cache;
}

TextCache::~TextCache() {
    if (block_ == nullptr) return;
    detail::cache_unbind(*block_);
    detail::release_pages(*block_); // freed once the GPU is done with them (D47)
    block_->~TextCacheBlock();
    mem::free(block_);
    block_ = nullptr;
}

TextCache::TextCache(TextCache&& other) noexcept : block_(other.block_) { other.block_ = nullptr; }

TextCache& TextCache::operator=(TextCache&& other) noexcept {
    if (this != &other) {
        this->~TextCache();
        block_ = other.block_;
        other.block_ = nullptr;
    }
    return *this;
}

bool TextCache::valid(CachedText entry) const { return block_ != nullptr && detail::cache_entry(*block_, entry) != nullptr; }

namespace {

/// A query's entry, after the frame's follow: a language switch overwrites the string block and a string reload frees
/// it, so a keyed entry's text is resolved again before it is read (review 039).
const detail::EntryRecord* followed_entry(detail::TextCacheBlock* block, CachedText entry) {
    if (block == nullptr) return nullptr;
    detail::cache_follow(*block);
    return detail::cache_entry(*block, entry);
}

} // namespace

int TextCache::line_count(CachedText entry) const {
    const detail::EntryRecord* e = followed_entry(block_, entry);
    return e != nullptr ? e->lines : 0;
}

Vec2 TextCache::size(CachedText entry) const {
    const detail::EntryRecord* e = followed_entry(block_, entry);
    return e != nullptr ? gfx::measure_text(e->text, detail::entry_shape(*e)) : Vec2{};
}

const char* TextCache::text(CachedText entry) const {
    const detail::EntryRecord* e = followed_entry(block_, entry);
    return e != nullptr && e->text != nullptr ? e->text : "";
}

void TextCache::set_resolver(TextCacheResolver resolver) {
    if (block_ != nullptr) block_->resolver = resolver;
}

TextCacheStats TextCache::stats() const {
    if (block_ == nullptr) return {};
    const detail::TextCacheBlock& b = *block_;
    TextCacheStats s = b.stats;
    s.entries = b.entries_used, s.max_entries = b.max_entries;
    s.lines = b.strips_used, s.max_lines = b.max_strips;
    s.text_bytes = b.text_spans.used(), s.max_text_bytes = b.max_text_bytes;
    s.page_area_used = static_cast<std::size_t>(b.packer.area_used());
    s.page_area = static_cast<std::size_t>(b.pages) * static_cast<std::size_t>(b.page_size) * static_cast<std::size_t>(b.page_size);
    s.bytes = b.block_bytes + s.page_area;
    s.needed_pages = detail::cache_needed_pages(b);
    s.fallbacks = 0;
    for (int i = 0; i < b.max_entries; ++i) s.fallbacks += b.entries[i].live && b.entries[i].fallback != detail::Fallback::None;
    // the frame's counts: this frame's when the cache already drew in a later one, else the last kept
    if (b.frame_seen != frame_count()) s.quads_last_frame = b.quads_frame, s.glyphs_last_frame = b.glyphs_frame;
    return s;
}

} // namespace nnh
