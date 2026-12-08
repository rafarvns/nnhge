#pragma once
// The model report (spec 038 FR-14, D71): one line of numbers per converted model, written by `nnh-assetc mesh ...
// --report FILE` into the build folder beside the depfile (never packed into the game):
//   <model>: triangles <t>, vertices <v> (in the file <f>), submeshes <s>, bytes <b>, radius <r>
// triangles, vertices and submeshes are what the engine's Mesh queries answer at run time; bytes are the vertex and
// index data the engine keeps in linear memory; "in the file" counts each POSITION accessor the model uses once, so a
// model whose primitives share vertices shows how many the converter duplicated. Pure; tests in
// tools/assetc/tests/test_mesh_report.cpp.

#include <cstdint>
#include <string>
#include <vector>

namespace nnh::assetc {

struct MeshNumbers {
    int triangles = 0;
    int vertices = 0;
    int file_vertices = 0;
    int submeshes = 0;
    std::uint32_t bytes = 0;
    float radius = 0;
};

/// The numbers of a converted `.nnhmesh` (validated by the engine's reader) and the model's own vertex count.
/// @return false when the bytes don't validate.
bool mesh_numbers(const std::vector<std::uint8_t>& nnhmesh, int file_vertices, MeshNumbers& out);

/// The report's line for `model` (no newline).
std::string mesh_report_line(const std::string& model, const MeshNumbers& n);

} // namespace nnh::assetc
