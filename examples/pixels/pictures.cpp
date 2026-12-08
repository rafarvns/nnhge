// The pictures the pixels example computes (pixels.hpp): integers only, the same bytes on every system.

#include "pixels.hpp"

void twinkle_pixels(std::uint32_t frame, std::uint32_t out[64]) {
    for (std::uint32_t i = 0; i < 64; ++i) {
        const std::uint32_t phase = (frame * 3 + i * 37) & 255;
        const int v = static_cast<int>(phase < 128 ? phase * 2 : (255 - phase) * 2);
        out[i] = rgba32(v, v, 160 + v * 95 / 255, 255);
    }
}

void minimap_pixels(std::uint32_t frame, std::uint32_t out[kMap * kMap]) {
    for (int y = 0; y < kMap; ++y)
        for (int x = 0; x < kMap; ++x) out[y * kMap + x] = (x % 16 == 0 || y % 16 == 0) ? rgba32(40, 90, 60) : rgba32(16, 40, 28);
    for (int d = 0; d < 6; ++d) { // a dot on a box path of its own size and speed
        const int side = 20 + d * 6, perimeter = side * 4;
        const int t = static_cast<int>((frame * static_cast<std::uint32_t>(1 + d % 3) + static_cast<std::uint32_t>(d) * 17u) %
                                       static_cast<std::uint32_t>(perimeter));
        const int edge = t / side, along = t % side;
        const int ox = (kMap - side) / 2, oy = (kMap - side) / 2;
        const int x = ox + (edge == 0 ? along : edge == 1 ? side - 1 : edge == 2 ? side - 1 - along : 0);
        const int y = oy + (edge == 0 ? 0 : edge == 1 ? along : edge == 2 ? side - 1 : side - 1 - along);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int px = x + dx, py = y + dy;
                if (px >= 0 && py >= 0 && px < kMap && py < kMap) out[py * kMap + px] = d == 0 ? rgba32(255, 220, 80) : rgba32(230, 90, 90);
            }
    }
}

void patch_base(std::uint32_t out[kPatch * kPatch]) {
    for (int y = 0; y < kPatch; ++y)
        for (int x = 0; x < kPatch; ++x) out[y * kPatch + x] = rgba32(x * 8, y * 8, 128);
}

void patch_rect(std::uint32_t out[kPatchPitch * kPatchH]) {
    for (int y = 0; y < kPatchH; ++y)
        for (int x = 0; x < kPatchPitch; ++x) // columns past kPatchW are the pitch's padding: never written
            out[y * kPatchPitch + x] = x < kPatchW ? rgba32(255 - x * 16, 40 + ((x + y) & 1) * 120, y * 28) : rgba32(255, 0, 255);
}

void patch_after(std::uint32_t out[kPatch * kPatch]) {
    std::uint32_t rows[kPatchPitch * kPatchH];
    patch_base(out);
    patch_rect(rows);
    for (int y = 0; y < kPatchH; ++y)
        for (int x = 0; x < kPatchW; ++x) out[(kPatchY + y) * kPatch + kPatchX + x] = rows[y * kPatchPitch + x];
}

void check_pattern(int parity, std::uint32_t out[64]) {
    const std::uint32_t colours[2][2] = {{rgba32(250, 60, 60), rgba32(60, 200, 90)}, {rgba32(70, 110, 250), rgba32(250, 230, 70)}};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            const int quadrant = (x >= 4 ? 1 : 0) ^ (y >= 4 ? 1 : 0) ^ parity;
            out[y * 8 + x] = colours[quadrant][(x + y) & 1];
        }
}
