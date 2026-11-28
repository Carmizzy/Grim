// Triangle meshes loaded from .mesh files (written by tools/blend_to_grim.py and
// tools/parts_to_grim.py; tools/make_lods.py adds lighter copies).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace eng {

// Unindexed triangles: every three vertices make one triangle, counter-clockwise
// seen from outside.
struct MeshData {
    std::string name;                   // the bone this mesh rides on
    std::vector<float> positions;       // x, y, z per vertex
    std::vector<float> normals;         // x, y, z per vertex
    std::vector<std::uint8_t> colors;   // r, g, b, a per vertex (sRGB; a = 250 means glowing)
    size_t vertexCount() const { return positions.size() / 3; }
};

// A lighter copy of a model for drawing far away: the same parts in the same
// order, with detail smaller than cell (in the model's units) merged away.
struct MeshLevel {
    float cell = 0;
    std::vector<MeshData> meshes;
};

// Loads every mesh in a .mesh file, and its lighter copies if it has them
// and levels is given. Returns false and fills error on failure.
bool loadMeshFile(const std::string& path, std::vector<MeshData>& out, std::string* error = nullptr,
                  std::vector<MeshLevel>* levels = nullptr);

} // namespace eng
