#include "rig_model.h"
#include <algorithm>

namespace eng {

bool RigModel::load(const std::string& rigPath, std::string* error) {
    files_.clear();
    DataFile file;
    if (!file.load(rigPath)) {
        if (error) *error = "cannot open " + rigPath;
        return false;
    }
    files_ = file.files;
    if (!file.error.empty()) {
        if (error) *error = file.error;
        return false;
    }
    std::string rigError;
    if (!rig.load(file, &rigError)) {
        if (error) *error = rigError;
        return false;
    }

    bool ok = true;
    bool changed = false;
    std::vector<MeshFile> next;
    for (const std::string& path : rig.meshFiles) {
        files_.push_back(path);
        std::error_code ec;
        auto t = std::filesystem::last_write_time(path, ec);
        auto old = std::find_if(cache_.begin(), cache_.end(), [&](const MeshFile& m) { return m.path == path; });
        if (old != cache_.end() && !ec && old->time == t) {
            next.push_back(std::move(*old));
            continue;
        }
        MeshFile mf;
        mf.path = path;
        mf.time = t;
        std::string meshError;
        if (!loadMeshFile(path, mf.meshes, &meshError, &mf.levels)) {
            if (error && ok) *error = meshError;
            ok = false;
        }
        next.push_back(std::move(mf));
        changed = true;
    }
    if (next.size() != cache_.size()) changed = true;
    cache_ = std::move(next);
    if (changed) {
        stale_.insert(stale_.end(), handles_.begin(), handles_.end());
        for (const auto& lh : levelHandles_) stale_.insert(stale_.end(), lh.begin(), lh.end());
        handles_.clear();
        levelHandles_.clear();
        meshes_.clear();
        for (const MeshFile& mf : cache_) meshes_.insert(meshes_.end(), mf.meshes.begin(), mf.meshes.end());
        // Levels of detail: the cell sizes of the file with the most, and for
        // each level every file's nearest copy no coarser than it (or its full meshes).
        levelCells_.clear();
        for (const MeshFile& mf : cache_)
            if (mf.levels.size() > levelCells_.size()) {
                levelCells_.clear();
                for (const MeshLevel& l : mf.levels) levelCells_.push_back(l.cell);
            }
        levelMeshes_.assign(levelCells_.size(), {});
        for (size_t k = 0; k < levelCells_.size(); ++k)
            for (const MeshFile& mf : cache_) {
                const std::vector<MeshData>* use = &mf.meshes;
                for (const MeshLevel& l : mf.levels)
                    if (l.cell <= levelCells_[k] * 1.0001f) use = &l.meshes;
                levelMeshes_[k].insert(levelMeshes_[k].end(), use->begin(), use->end());
            }
    }
    partMesh_.assign(rig.parts.size(), -1);
    for (size_t m = 0; m < meshes_.size(); ++m) {
        int p = rig.findPart(meshes_[m].name);
        if (p >= 0) partMesh_[p] = static_cast<int>(m);
    }
    return ok;
}

int RigModel::levelFor(float detail) const {
    int level = -1;
    for (size_t k = 0; k < levelCells_.size(); ++k)
        if (levelCells_[k] <= detail) level = static_cast<int>(k);
    return level;
}

size_t RigModel::trianglesAt(float detail) const {
    int level = levelFor(detail);
    const std::vector<MeshData>& list = level < 0 ? meshes_ : levelMeshes_[level];
    size_t n = 0;
    for (const MeshData& m : list) n += m.vertexCount() / 3;
    return n;
}

void RigModel::draw(Renderer& r, const Animator& animator, const Mat4& root, const Color* tintAll, float alpha,
                    float detail) {
    if (uploadedTo_ != r.id()) {  // a different renderer: the old handles mean nothing here
        handles_.clear();
        levelHandles_.clear();
        stale_.clear();
        uploadedTo_ = r.id();
    }
    for (int h : stale_) r.releaseMesh(h);
    stale_.clear();
    if (handles_.size() != meshes_.size()) {
        handles_.clear();
        for (const MeshData& m : meshes_) handles_.push_back(r.uploadMesh(m));
    }
    // Every level goes to the graphics card at once, so a model moving away
    // never hitches while its lighter copy uploads.
    if (levelHandles_.size() != levelMeshes_.size()) {
        levelHandles_.assign(levelMeshes_.size(), {});
        for (size_t k = 0; k < levelMeshes_.size(); ++k)
            for (const MeshData& m : levelMeshes_[k]) levelHandles_[k].push_back(r.uploadMesh(m));
    }
    int level = levelFor(detail);
    const std::vector<int>& use = level < 0 ? handles_ : levelHandles_[level];
    animator.matrices(root, scratch_, alpha);
    Color white{255, 255, 255, 255};
    for (size_t i = 0; i < scratch_.size() && i < rig.parts.size(); ++i) {
        const PartDef& part = rig.parts[i];
        if (part.visible) r.drawShape(part.shape, scratch_[i], tintAll ? *tintAll : part.color);
        int m = partMesh_[i];
        // Bones have size 1, so the part matrix is the bone's frame.
        if (m >= 0 && use[m] >= 0) r.drawMesh(use[m], scratch_[i], tintAll ? *tintAll : white);
    }
}

} // namespace eng
