// The model report (spec 038 T6.4, FR-14, AC-9): the numbers equal the converted mesh's as the engine's reader reads
// them (Mesh::triangle_count = indices / 3, vertex_count, submesh_count); a model whose submeshes share vertices shows
// both counts; `--report FILE` writes one line where it is told, beside nothing that gets packed.

#include <cstdio>
#include <filesystem>
#include <string>

#include "cli_fixture.hpp"
#include "convert_mesh.hpp"
#include "mesh/mesh_validate.hpp"
#include "mesh_report.hpp"
#include "test.hpp"

using nnh::assetc::Converted;
using nnh::assetc::MeshNumbers;
using nnh::assetc::Problem;

namespace {

const std::string kDir = NNH_GLTF_DIR;

bool numbers_of(const std::string& name, MeshNumbers& n) {
    nnh::assetc::DiskFiles files;
    Converted c;
    Problem p;
    int file_vertices = -1;
    if (!nnh::assetc::convert_mesh(files, kDir + "/" + name, kDir, c, p, nullptr, &file_vertices)) return false;
    return nnh::assetc::mesh_numbers(c.bytes, file_vertices, n);
}

} // namespace

NNH_TEST(mesh_report_equals_engine_counts) {
    MeshNumbers n;
    CHECK(numbers_of("cube_textured.gltf", n));
    CHECK(n.triangles == 12);
    CHECK(n.vertices == 24);
    CHECK(n.file_vertices == 24);
    CHECK(n.submeshes == 1);
    CHECK(n.bytes == 24u * 16u + 36u * 2u); // position + normal + uv: 16 bytes a vertex
    CHECK(n.radius > 0.8f && n.radius < 0.9f); // the half diagonal of a unit cube, 0.866
    MeshNumbers multi;
    CHECK(numbers_of("cutout_blend.gltf", multi)); // three primitives of one triangle, two materials
    CHECK(multi.submeshes == 2 && multi.triangles == 3);
    CHECK(!nnh::assetc::mesh_numbers({1, 2, 3}, 0, n)); // not a mesh
}

NNH_TEST(mesh_report_shared_vertices_both_counts) {
    MeshNumbers n;
    CHECK(numbers_of("shared_submeshes.gltf", n));
    CHECK(n.file_vertices == 4);
    CHECK(n.vertices > n.file_vertices); // the converter copied the shared quad into each submesh
    CHECK(n.submeshes == 2 && n.triangles == 2);
    const std::string line = nnh::assetc::mesh_report_line("models/quad.gltf", n);
    CHECK(line.find("models/quad.gltf: triangles 2, vertices ") == 0);
    CHECK(line.find("(in the file 4), submeshes 2, bytes ") != std::string::npos);
}

NNH_TEST(mesh_report_never_packed) {
    const std::string tmp = NNH_ASSETC_TEST_TMP;
    const std::string out = tmp + "/assets_out/shared.nnhmesh"; // what gets packed
    const std::string report = tmp + "/nnh_meshes/shared.nnhmesh.txt"; // the build folder's report
    std::error_code ec;
    std::filesystem::create_directories(tmp + "/assets_out", ec);
    std::filesystem::create_directories(tmp + "/nnh_meshes", ec);
    std::remove(report.c_str());
    const cli_test::Run r = cli_test::run({"mesh", kDir + "/shared_submeshes.gltf", out, "--assets", kDir, "--report",
                                           report});
    CHECK(r.code == 0);
    const std::string text = cli_test::read(report);
    CHECK(text.find("shared_submeshes.gltf: triangles 2") == 0);
    CHECK(text.back() == '\n');
    CHECK(!cli_test::exists(out + ".txt")); // nothing beside the packed file
    const cli_test::Run bad = cli_test::run({"map", kDir + "/shared_submeshes.gltf", out, "--assets", kDir, "--report",
                                             report});
    CHECK(bad.code != 0); // --report is the mesh command's only
}
