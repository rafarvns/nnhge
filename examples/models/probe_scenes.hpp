#pragma once
// The check's fixed probe scenes (spec 026 AC-7, FR-24): each draws a known picture with an orthographic camera
// (400×240 shows 4 × 2.4 world units, 100 px per unit) and lists probe pixels with the colour FR-10's formula gives
// and a tolerance per channel (plan P23: ±2 flat and nearest-textured, ±3 blended, ±10 lit). Probes sit ≥ 2 px from
// any edge.

#include <nnh/gfx3d.hpp>
#include <nnh/mesh.hpp>

#include "world.hpp"

struct ProbeExpect {
    nnh::Probe at;
    nnh::Color want;
    int tolerance = 2;
};

class ProbeScenes {
public:
    /// flat, textured, lit, cutout, blend, 2d, layouts; then 2d-after-opaque on the top and on the bottom screen:
    /// a blue fill, one opaque cube as the only (so the last) 3D draw, and a scale-4 built-in-font "H" over it on each
    /// screen. A glyph cell's column 0 is always empty (builtin_font.hpp), so it must show the blue: on the 3DS it shows
    /// the text colour if the 3D pass leaves citro2d's blending off (the bug fixed in video3d_3ds.cpp restore_2d_state).
    ///
    /// layouts (FB-053): the attribute layouts one after another in one pass — a quad with uv (layout 1), a quad with
    /// uv and vertex colours (3), the checker quad again (1), a quad with vertex colours and no uv (2), the layout-3
    /// quad again and that last quad drawn with vertex_colors = false (0). Each must show its own colour: on the 3DS a
    /// layout-3 draw overwrites the fixed white colour of the next layout-1 or layout-0 draw unless the pass sends the
    /// fixed attributes again when the layout changes (pass3d_3ds.cpp). Last, a strip of the uv + colour quad with
    /// vertex_colors = false (layout 1 reading 16 of its 20 bytes): yellow on the 3DS only with the padding component
    /// (vertex_buffer_layout(); layout 0's cyan quad tests the same for 12 of 16 bytes).
    static constexpr int kScenes = 9;
    static constexpr int kLayoutsScene = 6;
    static constexpr int kBottomScene = kScenes - 1; ///< the one scene drawn on the bottom screen
    static constexpr int kMaxProbes = 7;

    /// Makes the scenes' own meshes (a textured quad, a fine sphere, plain quads, vertex-coloured quads).
    /// @return false on failure.
    bool load(const World& world);
    /// Draws scene `i` (3D on the top screen, plus its 2D) for this frame.
    void draw(int i) const;
    /// Scene `i`'s name and probes; @return the probe count.
    int expect(int i, ProbeExpect* out) const;
    static const char* name(int i);
    /// The screen scene `i`'s probes read (the top one but for 2d-after-opaque-bottom).
    static nnh::Screen screen(int i);

    /// The stereo scene (probe_stereo.cpp, spec 026 AC-7): a red wall on the focal plane, a narrow green card nearer;
    /// the eyes are a fixed 0.25 units apart whatever the slider (> 0), so the card shifts ±7.8 px between them.
    void draw_stereo(float slider) const;
    /// Its probes in `eye` (0 left, 1 right); @return the count.
    static int expect_stereo(int eye, ProbeExpect* out);

private:
    void draw_2d_after_opaque() const;
    void draw_layouts() const;

    nnh::Mesh quad_tex_, quad_, sphere_, cube_;
    nnh::Mesh colour_uv_, colour_only_; ///< 1 × 1 quads facing +z: uv + magenta vertex colours; green ones, no uv
    const World* world_ = nullptr;
};
