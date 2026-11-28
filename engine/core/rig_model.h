// A Rig plus the meshes that ride on its bones, ready to draw.
#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include "datafile.h"
#include "mesh.h"
#include "partanim.h"
#include "renderer.h"

namespace eng {

class RigModel {
public:
    Rig rig;

    // Loads a rig file and the mesh files it names. A mesh file is only
    // re-read when it has changed on disk. Returns false and fills error on any
    // problem.
    bool load(const std::string& rigPath, std::string* error = nullptr);
    // Every file this model was built from, for watching for edits.
    const std::vector<std::string>& files() const { return files_; }
    bool hasMeshes() const { return !meshes_.empty(); }
    const std::vector<MeshData>& meshes() const { return meshes_; }

    // Draws the pose held by animator, alpha of the way from its previous
    // snapshot (see Animator::matrices). tintAll, if set, replaces the colour
    // of shape parts and tints meshes. detail: how much shape detail (in the
    // model's units) may be left out, because it would be smaller than a
    // pixel; the lightest level of detail that allows is drawn (0 = all of it).
    void draw(Renderer& r, const Animator& animator, const Mat4& root, const Color* tintAll = nullptr,
              float alpha = 1.0f, float detail = 0.0f);
    // The lighter copies available (cell sizes, smallest first), and the
    // triangles drawn at a given detail allowance, for testing.
    const std::vector<float>& levelCells() const { return levelCells_; }
    size_t trianglesAt(float detail) const;

private:
    std::vector<MeshData> meshes_;
    std::vector<int> partMesh_;   // per part: index into meshes_ (and each level's list), or -1
    std::vector<int> handles_;    // per mesh: renderer handle, empty until first draw
    std::vector<float> levelCells_;
    std::vector<std::vector<MeshData>> levelMeshes_;   // per level: parallel to meshes_
    std::vector<std::vector<int>> levelHandles_;
    int levelFor(float detail) const;
    std::vector<int> stale_;      // handles to release on the next draw
    unsigned uploadedTo_ = 0;     // id of the renderer that owns handles_
    std::vector<std::string> files_;
    struct MeshFile {
        std::string path;
        std::filesystem::file_time_type time{};
        std::vector<MeshData> meshes;
        std::vector<MeshLevel> levels;
    };
    std::vector<MeshFile> cache_;
    std::vector<Mat4> scratch_;
};

} // namespace eng
