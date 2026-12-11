// Nintendo 3DS: fog and saturation in the 3D pass (spec 040 part B, D65; the paths the console spikes T8.4/T8.5 proved
// on 2026-12-11, see docs/tech/devkitpro-3ds.md). Fog: the fog unit with the shared table (raster3d/fog_table.hpp,
// FogLut_FromArray), z-flip, the pass in W-buffer mode C3D_DepthMap(false, −1/near, 0): the depth is then
// (far − d)/(far − near), 1 at the near plane (the GREATER test and the 0 clear hold) and the fog index (1 − depth)·128
// is linear in d. Grey: combiner stage 3 x·½ + ½ (MULTIPLY_ADD), stage 4 DOT3_RGB with ½ + w/2 = (166, 202, 142),
// stage 5 INTERPOLATE(PREVIOUS_BUFFER = the lit colour, PREVIOUS = grey, constant alpha = s) with the buffer update mask
// 0x4 (a stage's buffer write is read two stages later). end restores citro3d's defaults, which citro2d expects.
// Colours for citro3d are 0xAABBGGRR words.

#include <3ds.h>
#include <citro3d.h>

#include "fog_table.hpp"
#include "video3d_3ds.hpp"

namespace nnh::platform::ctr {
namespace {

struct FogGrey {
    raster3d::FogTable table;    ///< the shared table, made when the fog's range changes
    raster3d::FogRange loaded{}; ///< the range `lut` holds
    bool lut_ready = false;
    C3D_FogLut lut{};            ///< citro3d copies its words into the command buffer at the next draw
    bool touched = false;        ///< a pass changed state that end must put back
};
FogGrey g_fg;

u32 abgr(int r, int g, int b, int a) {
    return static_cast<u32>(r) | (static_cast<u32>(g) << 8) | (static_cast<u32>(b) << 16) | (static_cast<u32>(a) << 24);
}

} // namespace

void fog_begin(const Pass3D& pass) {
    if (!pass.fog) return;
    g_fg.touched = true;
    const raster3d::FogRange range = raster3d::FogRange{pass.fog_start, pass.fog_end, pass.fog_near, pass.fog_far};
    if (!g_fg.lut_ready || !(range == g_fg.loaded)) {
        FogLut_FromArray(&g_fg.lut, g_fg.table.for_range(range));
        g_fg.loaded = range, g_fg.lut_ready = true;
    }
    // Core's projection is OpenGL's, column-major: near = P[14] / (P[10] − 1) when P[11] = −1 (perspective); an
    // orthographic projection (w = 1) already gives that depth with −1.
    float scale = -1.0f;
    if (pass.projection[11] != 0.0f) scale = -(pass.projection[10] - 1.0f) / pass.projection[14];
    C3D_DepthMap(false, scale, 0.0f);
    C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, true); // z-flip: entry 0 at the near plane
    C3D_FogColor(abgr(pass.fog_color.r, pass.fog_color.g, pass.fog_color.b, 0));
    C3D_FogLutBind(&g_fg.lut);
}

void fog_draw(bool on) { C3D_FogGasMode(on ? GPU_FOG : GPU_NO_FOG, GPU_PLAIN_DENSITY, true); }

void grey_stages(int s) {
    if (s >= 255) { // stages 3–5 pass the colour on, no buffer writes (combiners() leaves them so too)
        for (int i = 3; i < 6; ++i) C3D_TexEnvInit(C3D_GetTexEnv(i));
        C3D_TexEnvBufUpdate(C3D_Both, 0);
        return;
    }
    g_fg.touched = true;
    C3D_TexEnv* e3 = C3D_GetTexEnv(3); // x·½ + ½ (MULTIPLY_ADD: x × 128/255 + 128)
    C3D_TexEnvInit(e3);
    C3D_TexEnvSrc(e3, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_CONSTANT);
    C3D_TexEnvFunc(e3, C3D_RGB, GPU_MULTIPLY_ADD);
    C3D_TexEnvColor(e3, abgr(128, 128, 128, 255));
    C3D_TexEnv* e4 = C3D_GetTexEnv(4); // DOT3_RGB: (2a − 1)·(2k − 1) = colour · (77, 149, 29)/255
    C3D_TexEnvInit(e4);
    C3D_TexEnvSrc(e4, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(e4, C3D_RGB, GPU_DOT3_RGB);
    C3D_TexEnvColor(e4, abgr(166, 202, 142, 255));
    grey_level(s);
    C3D_TexEnvBufUpdate(C3D_RGB, 0x4);
}

void grey_level(int s) {
    C3D_TexEnv* e5 = C3D_GetTexEnv(5); // INTERPOLATE(buffer = the lit colour, previous = grey, constant alpha = s)
    C3D_TexEnvInit(e5);
    C3D_TexEnvSrc(e5, C3D_RGB, GPU_PREVIOUS_BUFFER, GPU_PREVIOUS, GPU_CONSTANT);
    C3D_TexEnvOpRgb(e5, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e5, C3D_RGB, GPU_INTERPOLATE);
    C3D_TexEnvColor(e5, abgr(0, 0, 0, s));
}

void fog_grey_end() {
    if (!g_fg.touched) return;
    g_fg.touched = false;
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); // citro3d's defaults (C3D_Init), which citro2d expects
    C3D_FogLutBind(nullptr);                              // no table left bound: nothing uploads it again
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_TexEnvBufUpdate(C3D_Both, 0);
}

} // namespace nnh::platform::ctr
