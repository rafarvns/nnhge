// The billboards' reservation (nnh/gfx3d.hpp reserve_billboards, spec 040 FR-2/FR-5, D64): the records and batch runs
// (one heap block, tag gfx3d) and two dynamic meshes of 4 vertices and 6 indices per billboard (linear memory on the
// 3DS, accounted Linear/meshes), alternated by frame. Replaced meshes are freed only once the GPU is done with every
// frame that may read them (D47), like released meshes.

#include "core/engine_state.hpp"
#include "gfx/gfx_state.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "memory/memory_internal.hpp"
#include "mesh/mesh_internal.hpp"
#include "nnh/assert.hpp"
#include "nnh/platform/video3d.hpp"

namespace nnh {

NNH_MEM_TAG_EXTERN(gfx3d);

namespace detail {
namespace {

constexpr int kMaxBillboards = 4096;

void destroy_dynamic(std::uintptr_t handle, std::size_t bytes) {
    if (handle == 0) return;
    platform::mesh_destroy(handle);
    mem_account(MemRegion::Linear, NNH_MEM_TAG_REF(meshes), bytes, false);
}

/// Hands the current dynamic meshes to the retired list (or frees them now when no frame may read them).
bool release_dynamic(State3D& g) {
    const std::size_t each = g.dynamic_bytes / 2;
    const bool wait = gpu_may_use_resources();
    int free_slots = 0;
    for (const RetiredMesh& r : g.retired) free_slots += r.stage == 0 ? 1 : 0;
    if (wait && g.dynamic[0] != 0 && free_slots < 2) return false; // the caller refuses
    for (const std::uintptr_t h : g.dynamic) {
        if (h == 0) continue;
        if (!wait) {
            destroy_dynamic(h, each);
            continue;
        }
        bool kept = false;
        for (RetiredMesh& r : g.retired)
            if (!kept && r.stage == 0) r = {h, each, 1}, kept = true;
    }
    g.dynamic[0] = g.dynamic[1] = 0;
    g.dynamic_bytes = 0;
    return true;
}

} // namespace

void billboards_free() {
    State3D& g = state3d();
    for (RetiredMesh& r : g.retired) {
        destroy_dynamic(r.handle, r.bytes);
        r = {};
    }
    const std::size_t each = g.dynamic_bytes / 2;
    for (std::uintptr_t& h : g.dynamic) destroy_dynamic(h, each), h = 0;
    mem::free(g.billboard_block);
    g.billboard_block = nullptr;
    g.billboards = nullptr;
    g.runs = nullptr;
    g.max_billboards = g.billboard_count = g.run_count = 0;
    g.dynamic_bytes = 0;
    g.last.max_billboards = 0;
}

void billboards_after_frame() {
    State3D& g = state3d();
    for (RetiredMesh& r : g.retired)
        if (r.stage == 1) r.stage = 2;
    if (g.billboards_written) g.parity ^= 1;
    g.billboards_written = false;
    g.billboard_count = g.run_count = 0;
}

void billboards_gpu_idle() {
    for (RetiredMesh& r : state3d().retired) {
        if (r.stage != 2) continue;
        destroy_dynamic(r.handle, r.bytes);
        r = {};
    }
}

} // namespace detail

Result<void> gfx3d::reserve_billboards(int n) {
    detail::gfx3d_link();
    detail::State3D& g = detail::state3d();
    if (!g.ready) return Error::make(ErrorCode::Unsupported, "reserve_billboards(): 3D is off (AppConfig::gfx.max_draws_3d)");
    if (n < 0 || n > detail::kMaxBillboards)
        return Error::make(ErrorCode::InvalidArgument, "reserve_billboards(%d): 0..%d", n, detail::kMaxBillboards);
    if (g.billboard_count > 0)
        return Error::make(ErrorCode::InvalidArgument, "reserve_billboards(): billboards are recorded this frame");
    if (!detail::release_dynamic(g))
        return Error::make(ErrorCode::LimitReached, "reserve_billboards(): too many reservations in one frame");
    mem::free(g.billboard_block);
    g.billboard_block = nullptr;
    g.billboards = nullptr, g.runs = nullptr;
    g.max_billboards = 0;
    g.last.max_billboards = 0;
    if (n == 0) return {};
    const std::size_t heap = (sizeof(detail::BillboardRecord) + sizeof(detail::BatchRun)) * static_cast<std::size_t>(n);
    g.billboard_block = mem::alloc(MemRegion::Heap, NNH_MEM_TAG_REF(gfx3d), heap, 8);
    // Indices: per quad TL, TR, BR, BL = 0..3, two counter-clockwise triangles (BL, BR, TR) and (BL, TR, TL).
    auto* indices = static_cast<std::uint16_t*>(mem::alloc(MemRegion::Heap, NNH_MEM_TAG_REF(gfx3d), 12u * n, 2));
    bool ok = g.billboard_block != nullptr && indices != nullptr;
    for (int q = 0; ok && q < n; ++q) {
        const auto v = static_cast<std::uint16_t>(q * 4);
        const std::uint16_t quad[6] = {static_cast<std::uint16_t>(v + 3), static_cast<std::uint16_t>(v + 2),
                                       static_cast<std::uint16_t>(v + 1), static_cast<std::uint16_t>(v + 3),
                                       static_cast<std::uint16_t>(v + 1), v};
        for (int k = 0; k < 6; ++k) indices[q * 6 + k] = quad[k];
    }
    platform::MeshInfo info[2];
    for (int m = 0; ok && m < 2; ++m)
        ok = platform::mesh_create_dynamic(static_cast<std::uint32_t>(n) * 4, indices, static_cast<std::uint32_t>(n) * 6,
                                           info[m]);
    mem::free(indices);
    if (!ok) { // only what this call made goes (never drawn); the replaced meshes stay retired until the GPU is done
        for (const platform::MeshInfo& made : info)
            if (made.handle != 0) platform::mesh_destroy(made.handle);
        mem::free(g.billboard_block);
        g.billboard_block = nullptr;
        return Error::make(ErrorCode::OutOfMemory, "reserve_billboards(%d): not enough memory (no reservation now)", n);
    }
    for (int m = 0; m < 2; ++m) {
        g.dynamic[m] = info[m].handle;
        g.dynamic_bytes += info[m].bytes;
        detail::mem_account(MemRegion::Linear, NNH_MEM_TAG_REF(meshes), info[m].bytes, true);
    }
    auto* p = static_cast<unsigned char*>(g.billboard_block);
    g.billboards = reinterpret_cast<detail::BillboardRecord*>(p);
    g.runs = reinterpret_cast<detail::BatchRun*>(p + sizeof(detail::BillboardRecord) * static_cast<std::size_t>(n));
    g.max_billboards = n;
    g.last.max_billboards = n;
    return {};
}

} // namespace nnh
