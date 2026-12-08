#pragma once
// The pixels example's shared pieces (spec 039, D69): the pictures it computes — an 8 × 8 twinkle, a 64 × 64 minimap, the
// check page's two patterns — and its three pages. Pixels are RGBA8 packed little-endian (bytes R, G, B, A on every
// system).

#include <cstdint>

#include <nnh/log.hpp>
#include <nnh/mesh.hpp>
#include <nnh/texture.hpp>

NNH_LOG_CHANNEL_EXTERN(demo);

constexpr std::uint32_t rgba32(int r, int g, int b, int a = 255) {
    return static_cast<std::uint32_t>(r) | static_cast<std::uint32_t>(g) << 8 | static_cast<std::uint32_t>(b) << 16 |
           static_cast<std::uint32_t>(a) << 24;
}

inline constexpr int kMap = 64; ///< the minimap's side

/// The twinkle at `frame`: each of the 64 texels a star whose brightness runs a triangle wave of its own phase.
void twinkle_pixels(std::uint32_t frame, std::uint32_t out[64]);
/// The minimap at `frame`: a grid and six dots on their paths (redrawn whole).
void minimap_pixels(std::uint32_t frame, std::uint32_t out[kMap * kMap]);
/// The check page's pattern of a frame parity (0, 1): quadrants of different colours, swapped between the two.
void check_pattern(int parity, std::uint32_t out[64]);

enum class Page { Showcase, Check, Bench };

/// Everything on the heap: the 3DS main-thread stack is small.
struct Pixels {
    nnh::Texture twinkle, minimap;
    nnh::Texture late, reference[2]; ///< the check page: changed after its draws / made with each pattern at load
    nnh::Mesh late_cube, reference_cube[2];
    std::uint32_t twinkle_px[64] = {};
    std::uint32_t map_px[kMap * kMap] = {};
    std::uint32_t pattern[2][64] = {};
    Page page = Page::Showcase;
    int page_frame = 0;
    bool alone = false; ///< PIXELS_DEMO=check|bench: exit when the page is done
    // the bench
    double sum_small = 0, sum_map = 0, worst_small = 0, worst_map = 0;
    int late_frames = 0;
};

bool pixels_load(Pixels& p);
void showcase_frame(Pixels& p);
/// @return false when the page is over (and the example should go back or exit).
bool check_frame(Pixels& p);
bool bench_frame(Pixels& p);
