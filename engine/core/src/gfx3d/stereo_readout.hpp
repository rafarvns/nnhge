#pragma once
// The stereo readout (spec 041 FR-12 – FR-14, Q5, Q6, D67): a frame's most negative and most positive parallax from
// the visible 3D draws' bounding spheres, the most negative one under the game's HUD zones, the count of frames past a
// threshold. The pure core (readout_*) is unit tested; the state and the public calls are Debug/Development only
// (stereo_readout.cpp: Release keeps the calls and does nothing). -ffp-contract=off.

#include "gfx3d/comfort.hpp"
#include "nnh/gfx3d.hpp"

namespace nnh::detail {

inline constexpr int kMaxHudZones = 4;

struct ReadoutZones {
    Rect rects[kMaxHudZones];
    int count = 0;
    float threshold = 0;
};

/// The frame's camera numbers the readout needs.
struct ReadoutView {
    StereoFrame frame;
    float cut = 0;    ///< nothing nearer is drawn: max(near plane, comfort depth)
    float p0 = 0;     ///< the centre projection's [0][0] and [1][1] (a sphere's centre pixel)
    float p5 = 0;
};
ReadoutView readout_view(const Camera3D& camera, float slider);

/// A frame's readout so far.
struct ReadoutFrame {
    bool any = false;
    float nearest = 0, farthest = 0;
    int nearest_draw = -1, farthest_draw = -1;
    bool under_zone = false;
    float zone_nearest = 0;
    int zone_draw = -1;
};

/// Adds a visible draw's sphere (centre in the centre camera's view space): its nearest point no nearer than the cut,
/// a background draw at infinity. `draw` = its call index.
void readout_add(ReadoutFrame& frame, const ReadoutView& view, const ReadoutZones& zones, Vec3 view_center,
                 float radius, bool background, int draw);

/// Ends a stereo frame: `out` gets the frame's values; frames and frames_over (zone_nearest < −threshold) counted.
void readout_end(const ReadoutFrame& frame, const ReadoutZones& zones, StereoReadout& out);

/// The overlay's line ("stereo -9.8#3 +10.4#0", with zones " hud -1.5 7/100"). @return false for a one-picture frame.
bool readout_line(const StereoReadout& r, bool zones, char* out, int size);

// The module's state (stereo_readout.cpp; Debug/Development only, empty in Release).
void stereo_readout_reset();                       ///< gfx3d_init: no zones, counts 0, readout {}
void stereo_readout_mono();                        ///< a frame that drew one picture
bool stereo_readout_begin(const ReadoutView& view); ///< a stereo frame: true when the readout is on (Debug/Dev)
void stereo_readout_add(Vec3 view_center, float radius, bool background, int draw);
void stereo_readout_finish();
bool stereo_readout_line(char* out, int size);      ///< the overlay's line (Gfx3DOps)

} // namespace nnh::detail
