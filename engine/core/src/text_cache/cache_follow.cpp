// A text cache's first call of a frame (spec 039 FR-6 – FR-8, D68; plan "The FR-7 log", "Following languages and
// fonts"): strips released in an earlier frame go back to their shelves, last frame's counts are kept, keyed entries
// (after a language switch or a string reload) and entries in game fonts (after a font reload) are composed again, and
// the first fallbacks are logged once with the capacities that would have been enough.

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "text/text_epoch.hpp"
#include "text_cache/cache_block.hpp"

namespace nnh::detail {
namespace {

const char* reason_text(Fallback why) {
    switch (why) {
    case Fallback::Pages: return "pages full";
    case Fallback::Lines: return "lines full";
    case Fallback::Wide: return "a line wider or taller than a page";
    case Fallback::Colour: return "a pre-coloured font";
    case Fallback::Box: return "a character drawn as a hollow box";
    case Fallback::Font: return "a released font";
    case Fallback::None: break;
    }
    return "";
}

void free_quarantined(TextCacheBlock& b, std::uint32_t now) {
    std::int32_t* link = &b.quarantine;
    while (*link != kNoStrip) {
        const std::int32_t r = *link;
        StripRecord& s = b.strips[r];
        if (s.released == now) { // released this frame: a draw recorded earlier may still show it
            link = &s.next;
            continue;
        }
        *link = s.next;
        b.packer.free(StripPlace{s.page, s.shelf, s.x, s.y}, s.span_w);
        s.next = b.free_strips;
        b.free_strips = r;
        --b.strips_used;
    }
}

void follow_text(TextCacheBlock& b) {
    const bool strings = g_text_epoch.strings != b.strings_seen;
    const bool fonts = g_text_epoch.fonts != b.fonts_seen;
    if (!strings && !fonts) return;
    b.strings_seen = g_text_epoch.strings, b.fonts_seen = g_text_epoch.fonts;
    for (int i = 0; i < b.max_entries; ++i) {
        EntryRecord& e = b.entries[i];
        if (!e.live) continue;
        const bool keyed = strings && e.kind == CacheText::Kind::Key;
        if (keyed) e.text = cache_resolve(b, e.key);
        if (keyed || (fonts && e.font != 0)) cache_compose(b, e, true);
    }
}

void write_log(TextCacheBlock& b) {
    b.logged = true;
    if constexpr (!build::kDevToolsEnabled) return;
    const int n = b.fallbacks_pending;
    const char* why = reason_text(b.first_reason);
    if (b.first_reason == Fallback::Pages) {
        NNH_LOG_WARN(text_cache, "%d texts drew with glyphs (%s); enough: pages = %d (page_size %d), lines = %d", n, why,
                     cache_needed_pages(b), b.page_size, b.stats.needed_lines);
    } else if (b.first_reason == Fallback::Lines) {
        NNH_LOG_WARN(text_cache, "%d texts drew with glyphs (%s); enough: lines = %d", n, why, b.stats.needed_lines);
    } else {
        NNH_LOG_WARN(text_cache, "%d texts drew with glyphs (%s)", n, why);
    }
}

} // namespace

int cache_needed_pages(const TextCacheBlock& b) {
    CapacityReplay replay(b.page_size);
    for (int i = 0; i < b.max_entries; ++i) {
        const EntryRecord& e = b.entries[i];
        if (!e.live) continue;
        for (std::int32_t r = e.first_strip; r != kNoStrip; r = b.strips[r].next) replay.add(b.strips[r].w, b.strips[r].h);
    }
    const int kept = b.failed_count < kFailedRing ? b.failed_count : kFailedRing;
    for (int i = 0; i < kept; ++i) {
        const StripSize& s = b.failed[(b.failed_count - kept + i) % kFailedRing];
        replay.add(s.w, s.h);
    }
    return replay.pages();
}

void cache_follow(TextCacheBlock& b) {
    const std::uint64_t now = frame_count();
    if (now == b.frame_seen) return;
    b.frame_seen = now;
    b.stats.quads_last_frame = b.quads_frame, b.stats.glyphs_last_frame = b.glyphs_frame;
    b.quads_frame = b.glyphs_frame = 0;
    free_quarantined(b, static_cast<std::uint32_t>(now));
    follow_text(b);
    if (!b.logged && b.fallbacks_pending > 0 && b.first_fallback_frame < now) write_log(b);
}

} // namespace nnh::detail
