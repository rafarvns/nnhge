#pragma once
// Billboards at the frame's end (spec 040 FR-2 – FR-5, D64): their size and sphere with the frame's camera, the runs
// of the order that become one submission each, and their quads written into this frame's dynamic mesh. Internal
// (billboard_batch.cpp, billboard_write.cpp). -ffp-contract=off.

#include "gfx3d/fades.hpp"
#include "gfx3d/pass3d.hpp"

namespace nnh::detail {

/// Billboard texture coordinates are quantised over 0..1 (mesh_quantize.hpp's rule): u = q × scale + offset.
inline constexpr float kBillboardUvScale = 0.5f / 32767.0f;
inline constexpr float kBillboardUvOffset = 0.5f;

/// prepare() step 1: each billboard's world size this frame (FR-4: pixels at its depth) and its sphere (its position,
/// the farthest corner). `view` is the centre camera's; a background billboard's position is relative to the camera.
void billboards_place(State3D& g, const Camera3D& camera, const Mat4& view);

/// prepare() step 4: walks the order as the pass draws it (background, opaque parts, blended parts, overlays) and
/// marks runs of consecutive billboards with the same material, group and fade settings (a background billboard is
/// always alone); writes every run's quads, in order, into this frame's dynamic mesh, quantised over the run's bounds.
void billboards_batch(State3D& g, const Order& order, const Camera3D& camera);

/// The platform draw of the run record `i` leads (false for the run's other records and for records not drawn):
/// its index range of the dynamic mesh, `view` with the run's decode folded in, the material with a white tint (the
/// tint is in the vertex colours). Depth state and fades are the pass's (apply_presentation).
bool billboard_batch_draw(const State3D& g, int i, const Mat4& view, platform::Draw3D& out);

/// A billboard run's fade pairs: its settings' pairs whether or not they bite (a pair that can't bite is 1 there), so
/// every billboard of the run fades by its own depth. A comfort pair (spec 041) replaces the near one (record_fades).
void billboard_run_fades(const DrawRecord& r, float near_plane, float out[4], const ComfortPair& comfort = {});

/// Two materials that draw the same (every member equal).
bool same_material(const Material3D& a, const Material3D& b);

/// billboard_write.cpp: writes run `run`'s quads (its billboards in `members`, in order) into `vertices` (20-byte
/// layout) from quad `run.first`, and sets the run's decode.
void write_run(const State3D& g, const Camera3D& camera, const std::uint16_t* members, BatchRun& run,
               std::uint8_t* vertices);

} // namespace nnh::detail
