#pragma once
// One whole model conversion (spec 026 FR-6, D42): a glTF 2.0 file (.gltf + its .bin files, or .glb) → `.nnhmesh` bytes
// and the files it was made from (the model, its buffers, its PNGs). No disk writes; files through a FileSource.

#include <string>
#include <vector>

#include "convert.hpp"

namespace nnh::assetc {

/// Converts `model_path` (inside `assets_root`). False with `problem` set (`file: reason (at $.json.path)`). `notes`
/// (optional) receives one line per ignored feature (skins, animations, PBR maps, …). `file_vertices` (optional, spec
/// 038 FR-14) receives the vertices of the POSITION accessors the model uses, each accessor counted once.
bool convert_mesh(FileSource& files, const std::string& model_path, const std::string& assets_root, Converted& out,
                  Problem& problem, std::vector<std::string>* notes = nullptr, int* file_vertices = nullptr);

} // namespace nnh::assetc
