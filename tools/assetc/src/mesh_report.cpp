// The model report (see mesh_report.hpp).

#include "mesh_report.hpp"

#include <cstdio>

#include "mesh/mesh_validate.hpp"

namespace nnh::assetc {

bool mesh_numbers(const std::vector<std::uint8_t>& nnhmesh, int file_vertices, MeshNumbers& out) {
    nnh::detail::mesh::MeshView view;
    char why[64];
    if (!nnh::detail::mesh::validate(nnhmesh.data(), nnhmesh.size(), view, why, sizeof why)) return false;
    const auto& h = view.header;
    out.triangles = static_cast<int>(h.index_count / 3);
    out.vertices = static_cast<int>(h.vertex_count);
    out.file_vertices = file_vertices;
    out.submeshes = h.submesh_count;
    out.bytes = h.vertex_count * h.stride + h.index_count * 2;
    out.radius = h.sphere[3];
    return true;
}

std::string mesh_report_line(const std::string& model, const MeshNumbers& n) {
    char line[256];
    std::snprintf(line, sizeof line, "%s: triangles %d, vertices %d (in the file %d), submeshes %d, bytes %u, radius %.3f",
                  model.c_str(), n.triangles, n.vertices, n.file_vertices, n.submeshes, static_cast<unsigned>(n.bytes),
                  static_cast<double>(n.radius));
    return line;
}

} // namespace nnh::assetc
