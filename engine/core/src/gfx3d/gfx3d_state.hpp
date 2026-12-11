#pragma once
// The 3D module's state (spec 026): capacities, the frame's draw records, cameras, lights, stats. Internal; one
// instance, single-threaded. Reserved once at init when AppConfig::gfx.max_draws_3d > 0 (FR-26).

#include <cstdint>

#include "nnh/app.hpp"
#include "nnh/gfx.hpp"
#include "nnh/gfx3d.hpp"

namespace nnh::detail {

inline constexpr std::uint8_t kRecordHasMaterial = 1;
inline constexpr std::uint8_t kRecordGroupShift = 1;  ///< bits 1..2: the DrawGroup3D (spec 040)
inline constexpr std::uint8_t kRecordGroupMask = 6;
inline constexpr std::uint8_t kRecordBillboard = 8;   ///< `reserved` is the billboard's index (spec 040)
inline constexpr std::uint8_t kRecordFading = 16;     ///< set by the pass: a fade can bite this frame (spec 040)

/// One recorded draw (104 bytes on a 64-bit PC): the model's rows 0..2, an optional material, the mesh by handle,
/// the group, fades and saturation (spec 040).
struct DrawRecord {
    float model[12];             ///< rows 0..2 of the model matrix (row-major)
    Material3D material;         ///< the override when flags & kRecordHasMaterial
    std::uint32_t mesh_generation;
    std::int16_t mesh_slot;
    std::int8_t submesh;         ///< −1 = all
    std::uint8_t flags;
    Color tint;
    std::uint16_t call;          ///< call index this frame
    std::uint16_t reserved;      ///< a billboard's index (kRecordBillboard)
    float near_fade;             ///< spec 040 FR-10 (0 = off)
    float fade_start, fade_end;  ///< spec 040 FR-9 (off unless end > start)
    float saturation;            ///< spec 040 FR-11: 0..1, or −1 = the screen's
};

inline DrawGroup3D record_group(const DrawRecord& r) {
    return static_cast<DrawGroup3D>((r.flags & kRecordGroupMask) >> kRecordGroupShift);
}

/// A recorded billboard (spec 040, billboard_record.cpp): what the pass needs to place its quad at the frame's end.
struct BillboardRecord {
    Vec3 position;
    Vec2 size;          ///< as given (pixels when `pixels`)
    Vec2 world;         ///< the size in world units this frame (the pass computes it)
    float rotation;
    Vec2 pivot;
    Vec3 axis;
    float uv[4];        ///< u0, v0, u1, v1 (v = 0 at the image's top)
    std::uint8_t facing;
    bool pixels;
    std::uint16_t run;  ///< this frame: the batch it is drawn in (index into State3D::runs)
};

/// One batch of billboards this frame (billboard_batch.cpp): quads [first, first + count) of the frame's dynamic mesh,
/// quantised over the run's bounds.
struct BatchRun {
    std::uint16_t first = 0;
    std::uint16_t count = 0;
    std::uint16_t lead = 0; ///< the draw record that draws it (the run's first in the order)
    float pos_scale[3] = {1, 1, 1};
    float pos_offset[3] = {0, 0, 0};
};

/// A dynamic mesh freed once the GPU is done with every frame that may read it (billboard_reserve.cpp).
struct RetiredMesh {
    std::uintptr_t handle = 0;
    std::size_t bytes = 0;
    std::uint8_t stage = 0; ///< 0 free, 1 released this frame, 2 retired (freed at the next GPU wait)
};

struct State3D {
    bool ready = false;
    int max_draws = 0;
    DrawRecord* records = nullptr;
    Sphere* spheres = nullptr;       ///< world bounding sphere per record (hot array for culling)
    std::uint16_t* order = nullptr;  ///< the frame's submission order
    std::uint16_t* scratch = nullptr;
    float* keys = nullptr;           ///< view depth per record (blended sort)
    bool* visible = nullptr;         ///< per record, this frame: inside the view
    bool* blended = nullptr;         ///< per record: draws a blended or additive part, or can fade this frame
    std::uint8_t* groups = nullptr;  ///< per record this frame: its DrawGroup3D (the order reads it; spec 040)
    int count = 0;
    int dropped = 0;
    int dropped_total = 0;
    int peak = 0;
    int frame_culled = 0;            ///< this frame so far (copied to `last` when it ends)
    int frame_triangles[2] = {0, 0};
    int frame_eyes = 0;
    int frame_submissions = 0;       ///< draw_3d calls of the first picture (spec 040)
    // Billboards (spec 040, reserve_billboards): records, runs, two dynamic meshes alternated by frame.
    BillboardRecord* billboards = nullptr;
    BatchRun* runs = nullptr;
    void* billboard_block = nullptr; ///< records and runs (Heap, tag gfx3d)
    int max_billboards = 0;
    int billboard_count = 0;         ///< recorded this frame
    int run_count = 0;               ///< batches this frame
    std::uintptr_t dynamic[2] = {0, 0};
    std::size_t dynamic_bytes = 0;   ///< linear bytes of both (accounted Linear/meshes)
    int parity = 0;                  ///< the dynamic mesh this frame writes
    bool billboards_written = false; ///< this frame wrote quads (the parity flips when it ends)
    RetiredMesh retired[4];          ///< replaced dynamic meshes waiting for the GPU (D47)
    float comfort_cut = 0;           ///< spec 041: this frame's comfort pair (fades.hpp ComfortPair), 0 = none
    float comfort_full = 0;
    Camera3D cameras[2];
    Lighting lighting[2];
    Fog3D fog[2];                    ///< spec 040 FR-8 (fog.cpp)
    float saturation[2] = {1, 1};    ///< spec 040 FR-11: the screens' factors
    int world_layer[2] = {8, 8};
    Stats3D last{};
    bool debug_draw = false;
};

State3D& state3d();

/// gfx3d_init.cpp: reserves everything (records, spheres, order, sort scratch), the mesh table and the platform's 3D.
bool gfx3d_init(const GfxConfig& config);
void gfx3d_shutdown();
/// True between gfx3d_init and gfx3d_shutdown.
bool gfx3d_ready();
/// screen_pass.cpp: the screen's 2D pass with the 3D pass inside. False when it has no 3D draws this frame.
bool gfx3d_submit_screen(Screen screen);
/// After the frame: stats kept, the records cleared for the next one.
void gfx3d_frame_done();
/// probe.cpp: answers a pending probe request from the frame that just ended (Debug/Development).
void gfx3d_probes_after_frame();
/// stats3d.cpp: the overlay's 3D line.
bool gfx3d_overlay_line(char* out, int size);
/// debug_draw3d.cpp: records the debug lines of `screen`'s draws (Debug/Development, when on).
void gfx3d_debug_lines(Screen screen);

/// camera3d.cpp: a camera's view matrix (world → camera, rigid) and projection (OpenGL clip space, 400×240 aspect).
Mat4 camera_view(const Camera3D& camera);
Mat4 camera_projection(const Camera3D& camera);
/// A valid camera: finite, planes and field of view in range, a usable rotation.
bool camera_valid(const Camera3D& camera);

/// material_check.cpp: false when `m` has an out-of-range value; then `m` is clamped to a valid one.
bool check_material(Material3D& m);

/// billboard_reserve.cpp: frees the billboards' records and dynamic meshes now (shutdown, after the GPU finished).
void billboards_free();
/// After a frame was submitted: dynamic meshes replaced this frame wait for the next GPU wait; the parity flips.
void billboards_after_frame();
/// After the platform waited for the GPU: frees the retired dynamic meshes.
void billboards_gpu_idle();

} // namespace nnh::detail
