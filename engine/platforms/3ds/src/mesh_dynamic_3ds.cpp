// Nintendo 3DS: dynamic meshes (contract nnh/platform/video3d.hpp, spec 040 D64): billboard quads core rewrites every
// frame. The vertices (20-byte layout, flags 3) and the fixed indices live in linear memory like any mesh; after core
// writes a frame's vertices, mesh_dynamic_written() flushes them from the data cache so the GPU reads them. Core
// alternates two such meshes by frame (C3D_FRAME_SYNCDRAW already waits for the previous frame's GPU work).

#include <3ds.h>

#include <cstring>
#include <new>

#include "context_3ds.hpp"
#include "video3d_3ds.hpp"

namespace nnh::platform {

bool mesh_create_dynamic(std::uint32_t capacity, const std::uint16_t* indices, std::uint32_t index_count,
                         MeshInfo& out) {
    out = {};
    const std::size_t vbytes = static_cast<std::size_t>(capacity) * 20, ibytes = index_count * 2u;
    auto* m = new (std::nothrow) ctr::Mesh3D;
    void* vertices = linearAlloc(vbytes);
    void* index_memory = linearAlloc(ibytes);
    if (m == nullptr || vertices == nullptr || index_memory == nullptr) {
        delete m;
        linearFree(vertices);
        linearFree(index_memory);
        ctr::set_error("no linear memory for the billboards");
        return false;
    }
    std::memset(vertices, 0, vbytes);
    std::memcpy(index_memory, indices, ibytes);
    GSPGPU_FlushDataCache(vertices, vbytes);
    GSPGPU_FlushDataCache(index_memory, ibytes);
    m->vertices = vertices;
    m->indices = static_cast<std::uint16_t*>(index_memory);
    m->stride = 20;
    m->flags = 3;
    m->bytes = vbytes + ibytes;
    out.handle = reinterpret_cast<MeshHandle>(m);
    out.bytes = m->bytes;
    return true;
}

void* mesh_dynamic_vertices(MeshHandle handle) {
    auto* m = reinterpret_cast<ctr::Mesh3D*>(handle);
    return m != nullptr ? m->vertices : nullptr;
}

void mesh_dynamic_written(MeshHandle handle, std::uint32_t vertex_count) {
    auto* m = reinterpret_cast<ctr::Mesh3D*>(handle);
    if (m == nullptr || vertex_count == 0) return;
    GSPGPU_FlushDataCache(m->vertices, static_cast<u32>(vertex_count) * 20u);
}

} // namespace nnh::platform
