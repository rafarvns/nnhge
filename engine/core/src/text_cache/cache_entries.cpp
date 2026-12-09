// A text cache's entries (nnh/text_cache.hpp; spec 039 FR-2, FR-6, FR-8): add (the text kept as a copy, a borrowed
// pointer or a resolved key, then composed), set, refresh, release (its strips quarantined until a later frame), clear,
// keys resolved again.

#include <cstring>

#include "text/layout.hpp"
#include "text_cache/cache_block.hpp"

namespace nnh {
namespace detail {
namespace {

/// Keeps `t` for `e`: a copy into the text bytes, a borrowed pointer, or a key resolved now. False when a copy doesn't
/// fit (nothing changed then).
bool keep_text(TextCacheBlock& b, EntryRecord& e, const CacheText& t) {
    int at = -1, bytes = 0;
    const char* text = "";
    if (t.kind() == CacheText::Kind::Copy) {
        bytes = static_cast<int>(std::strlen(t.text())) + 1;
        at = b.text_spans.alloc(bytes);
        if (at < 0) {
            const int needed = b.text_spans.used() + bytes;
            b.stats.needed_text_bytes = needed > b.stats.needed_text_bytes ? needed : b.stats.needed_text_bytes;
            return false;
        }
        std::memmove(b.text + at, t.text(), static_cast<std::size_t>(bytes));
        text = b.text + at;
        const int used = b.text_spans.used();
        b.stats.needed_text_bytes = used > b.stats.needed_text_bytes ? used : b.stats.needed_text_bytes;
    } else if (t.kind() == CacheText::Kind::Borrow) {
        text = t.text();
    } else if (t.kind() == CacheText::Kind::Key) {
        text = cache_resolve(b, t.key_value());
    }
    if (e.copy_at >= 0) b.text_spans.free(e.copy_at, e.copy_bytes);
    e.copy_at = at, e.copy_bytes = bytes;
    e.text = text;
    e.kind = t.kind();
    e.key = t.key_value();
    return true;
}

/// Forgets a live entry: strips quarantined, copy freed, handle stale.
void forget(TextCacheBlock& b, EntryRecord& e) {
    cache_quarantine_strips(b, e);
    if (e.copy_at >= 0) b.text_spans.free(e.copy_at, e.copy_bytes);
    b.strips_wanted -= e.wanted;
    const std::uint16_t next = static_cast<std::uint16_t>(e.generation + 1);
    e = EntryRecord{};
    e.generation = next != 0 ? next : 1;
    --b.entries_used;
}

} // namespace

const char* cache_resolve(const TextCacheBlock& b, std::uint32_t key) {
    const char* text = b.resolver ? b.resolver(key) : nullptr;
    return text != nullptr ? text : "";
}

TextOptions entry_shape(const EntryRecord& e) {
    TextOptions o;
    o.font.id = e.font;
    o.scale = e.scale;
    o.wrap_width = e.wrap_width;
    o.max_lines = e.max_lines;
    o.shadow = e.shadow;
    o.outline_color = Color{0, 0, 0, static_cast<std::uint8_t>(e.outline ? 255 : 0)};
    return o;
}

void cache_clear(TextCacheBlock& b) {
    for (int i = 0; i < b.max_entries; ++i)
        if (b.entries[i].live) forget(b, b.entries[i]);
}

} // namespace detail

CachedText TextCache::add(CacheText text, const TextOptions& shape) {
    using namespace detail;
    if (block_ == nullptr) {
        text_cache_misuse("TextCache::add on an empty cache");
        return {};
    }
    TextCacheBlock& b = *block_;
    cache_follow(b);
    int slot = 0;
    while (slot < b.max_entries && b.entries[slot].live) ++slot;
    if (slot == b.max_entries) {
        b.stats.needed_entries = b.max_entries + 1 > b.stats.needed_entries ? b.max_entries + 1 : b.stats.needed_entries;
        text_cache_misuse("TextCache::add: every entry is in use (TextCacheDesc::entries)");
        return {};
    }
    EntryRecord& e = b.entries[slot];
    if (!keep_text(b, e, text)) {
        text_cache_misuse("TextCache::add: the copied texts' bytes are full (TextCacheDesc::text_bytes)");
        return {};
    }
    e.font = shape.font.id;
    e.scale = static_cast<std::uint8_t>(clamp_text_scale(shape.scale));
    e.wrap_width = shape.wrap_width > 0 ? shape.wrap_width : 0;
    e.max_lines = static_cast<std::int16_t>(shape.max_lines > 0 ? (shape.max_lines < 32767 ? shape.max_lines : 32767) : 0);
    e.shadow = shape.shadow;
    e.outline = shape.outline_color.a > 0;
    e.live = true;
    ++b.entries_used;
    b.stats.needed_entries = b.entries_used > b.stats.needed_entries ? b.entries_used : b.stats.needed_entries;
    cache_compose(b, e, false);
    return CachedText{static_cast<std::uint32_t>(slot + 1) | (static_cast<std::uint32_t>(e.generation) << 16)};
}

void TextCache::set(CachedText entry, CacheText text) {
    using namespace detail;
    if (block_ == nullptr) return text_cache_misuse("TextCache::set on an empty cache");
    cache_follow(*block_);
    EntryRecord* e = cache_entry(*block_, entry);
    if (e == nullptr) return text_cache_misuse("TextCache::set of a released or stale entry");
    if (!keep_text(*block_, *e, text)) {
        return text_cache_misuse("TextCache::set: the copied texts' bytes are full (TextCacheDesc::text_bytes)");
    }
    cache_compose(*block_, *e, true);
}

void TextCache::refresh(CachedText entry) {
    using namespace detail;
    if (block_ == nullptr) return text_cache_misuse("TextCache::refresh on an empty cache");
    cache_follow(*block_);
    EntryRecord* e = cache_entry(*block_, entry);
    if (e == nullptr) return text_cache_misuse("TextCache::refresh of a released or stale entry");
    if (e->kind == CacheText::Kind::Key) e->text = cache_resolve(*block_, e->key);
    cache_compose(*block_, *e, true);
}

void TextCache::release(CachedText entry) {
    using namespace detail;
    if (block_ == nullptr) return text_cache_misuse("TextCache::release on an empty cache");
    cache_follow(*block_);
    EntryRecord* e = cache_entry(*block_, entry);
    if (e == nullptr) return text_cache_misuse("TextCache::release of a released or stale entry");
    forget(*block_, *e);
}

void TextCache::clear() {
    if (block_ == nullptr) return;
    detail::cache_follow(*block_);
    detail::cache_clear(*block_);
}

void TextCache::text_changed() {
    using namespace detail;
    if (block_ == nullptr) return;
    TextCacheBlock& b = *block_;
    cache_follow(b);
    for (int i = 0; i < b.max_entries; ++i) {
        EntryRecord& e = b.entries[i];
        if (!e.live || e.kind != CacheText::Kind::Key) continue;
        e.text = cache_resolve(b, e.key);
        cache_compose(b, e, true);
    }
}

} // namespace nnh
