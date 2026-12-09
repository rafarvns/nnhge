#pragma once
// The text example's cached pages (spec 039, D68): the case table drawn by glyphs and from a cache on alternate frames
// (identical pictures), and the HUD bench (about 200 static characters and 20 changing ones, by glyphs and cached).

#include <cstdint>

#include <nnh/font.hpp>
#include <nnh/log.hpp>
#include <nnh/text_cache.hpp>

NNH_LOG_CHANNEL_EXTERN(demo);

inline constexpr int kCases = 18;
inline constexpr int kHudLabels = 10;

struct CachedPage {
    nnh::TextCache cache;
    nnh::Font body, title, ja, hud;
    nnh::CachedText entries[kCases];
    int frame = 0;
    bool open = false;
};

struct HudBench {
    nnh::TextCache cache;
    nnh::CachedText labels[kHudLabels];
    int frame = 0;
    double compose_ms = 0;
    double record[2] = {}, submit[2] = {}; ///< sums per mode: 0 glyphs, 1 cached
    int frames[2] = {};
    int late[2] = {}; ///< frames over 17.5 ms while drawing glyphs, cached
    bool open = false;
};

/// Loads the fonts, makes the cache and adds every case (load time). Logs the self-check sum.
bool cached_open(CachedPage& page);
/// One frame: even frames by glyphs, odd ones cached — the same picture.
void cached_frame(CachedPage& page);
void cached_close(CachedPage& page);

bool hud_open(HudBench& bench);
/// @return false when the bench is over (its numbers logged).
bool hud_frame(HudBench& bench);
void hud_close(HudBench& bench);
