#pragma once
// The models presentation page (spec 040, AC-8/AC-9/AC-10): seven pages of the 3D presentation options —
//   billboards  screen-facing, axis-facing (trees) and pixel-sized billboards (markers), one texture batched
//   additive    additive glows and an additive sphere over a bright plane, a blended square beside them
//   overlay     a reticle and a marker drawn over a sphere that hides them otherwise
//   nearfade    a subdivided floor fading out near the camera, a field of streaks fading out by distance
//   sky         a background sphere and sun behind cubes 35 units away, with a far plane of 40
//   fog         (part B) fog 8..40 matched to the clear colour over a floor and pillars; probe quads at view depths 4,
//               24 and 46, two overlapping pairs drawn in both orders, a marker whose material opts out
//   grey        (part B) the world at saturation 0 with the ship in colour; lit quads at saturation 1, 0 and 0.5
// L/R: page; X: the check (the self-check sum, then probe pixels on every page and, with the slider up, the overlay
// in both eyes); Y: the bench (presentation_bench.cpp); B: the showcase; START: quit. MODELS_SHOT=<page> starts on
// that page. Logs "presentation: <page>", "presentation: PASS <sum>", "presentation probes: PASS" (or the first FAIL
// with its page, pixel, got and want), "presentation probes stereo: PASS" (or "skipped (slider at 0)"); part B's pages
// also log "presentation probes fog: PASS" and "presentation probes grey: PASS" when they pass.

#include <nnh/gfx3d.hpp>
#include <nnh/mesh.hpp>
#include <nnh/scene.hpp>

#include "world.hpp"

/// The pages (presentation_pages.cpp). `t` = frames since the page was entered; the probe pose is t = 0.
class PresentationPages {
public:
    static constexpr int kPages = 7;
    static constexpr int kPartAPages = 5; ///< billboards .. sky; fog and grey (part B) follow
    static const char* name(int page);
    /// The page `name` names, or −1.
    static int find(const char* name);
    bool load(const World& world);
    void release();
    /// Sets the page's camera and lighting and records its draws for this frame.
    void draw(int page, int t) const;
    /// The camera page `page` uses at frame `t`.
    static nnh::Camera3D camera(int page, int t);
    /// The fog page (presentation_fog_grey.cpp, part B): `fog_on` false draws it without fog (the bench's base case),
    /// `screen_saturation` is the screen's saturation (1 on the page; the bench's "saturation every draw" case passes
    /// 0.5), `backdrop` adds an opaque quad behind everything that fills the screen (the bench's fog cases: every pixel
    /// fogged). Sets the camera, the lighting and the clear colour.
    void fog(int t, bool fog_on = true, float screen_saturation = 1, bool backdrop = false) const;
    /// The fog page's fog and clear colour.
    static constexpr nnh::Color kFogColour{190, 200, 220, 255};

private:
    void billboards(int t) const;
    void additive(int t) const;
    void overlay(int t) const;
    void nearfade(int t) const;
    void sky(int t) const;
    void grey(int t) const;

    const World* world_ = nullptr;
    nnh::Mesh floor_;  ///< 40 × 40, 32 subdivisions (the near fade needs vertices about its length apart)
    nnh::Mesh wall_;   ///< make_quad 8 × 5 (the additive page's bright backdrop)
    nnh::Mesh sky_;    ///< a sphere of radius 1 seen from inside (the background)
    nnh::Mesh ball_;   ///< a sphere of radius 1.5
    nnh::Mesh quad_;   ///< make_quad 1 × 1 (part B's probe quads)
};

/// A probe and the colour it must read (presentation_probes.cpp). Part B's grey probes are relative: `relative` ≥ 0
/// makes `want` the plan's reference saturation `saturation` (0..255) of what probe `relative` read.
struct PresentationProbe {
    nnh::Probe at;
    nnh::Color want;
    int tolerance = 2;
    int relative = -1;
    int saturation = 255;
};

/// The page's probes in the probe pose; @return the count (≤ kMaxPresentationProbes).
inline constexpr int kMaxPresentationProbes = 8;
/// Part B (presentation_fog_grey.cpp): the fog page's probes and the grey page's.
int fog_probes(PresentationProbe* out);
int grey_probes(PresentationProbe* out);
/// The plan's reference saturation (spec 040 D65): grey = (77 r + 150 g + 29 b + 128)/256, then
/// (grey · (255 − s) + c · s + 127)/255.
nnh::Color reference_saturation(nnh::Color c, int s);
int presentation_probes(int page, PresentationProbe* out);
/// The overlay page's stereo probes for `eye` at `slider`; @return the count.
int presentation_stereo_probes(int eye, float slider, PresentationProbe* out);

class PresentationScene : public nnh::Scene {
public:
    PresentationScene(World& world, Demos& demos) : world_(world), demos_(demos) {}
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    enum class Mode { Show, Check, Bench };
    void update_check();
    /// Phase 1 of a probe page: compares the answer when it comes. @return true when it is finished.
    bool compare(const PresentationProbe* e, int n, const char* what);
    void bench_update();
    void bench_draw();

    World& world_;
    Demos& demos_;
    PresentationPages pages_;
    Mode mode_ = Mode::Show;
    int page_ = 0;
    int t_ = 0;
    // The check: 0 = the self-check line, 1..kPages = pages, kPages + 1.. = the stereo eyes, then done.
    int step_ = 0;
    int phase_ = 0;
    int waited_ = 0;
    bool failed_ = false;
    float slider_ = 0;
    // The bench (presentation_bench.cpp).
    int case_ = 0;
    int frame_ = 0;
    int frames_per_case_ = 600;
    std::int64_t sum_ns_ = 0, worst_ns_ = 0, sub_ns_ = 0;
    std::int64_t gpu_ns_ = 0, gpu_worst_ns_ = 0; ///< profile::frame_parts().gpu, when the platform measures it
    int gpu_frames_ = 0;
    int missed_ = 0, submissions_ = 0;
    nnh::Mesh quad_; ///< the "64 separate" case's quad
    bool load_failed_ = false;
    char status_[96] = {};
};
