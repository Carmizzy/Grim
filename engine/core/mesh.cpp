#include "mesh.h"
#include <cstring>
#include <fstream>
#include <iterator>

namespace eng {

namespace {
struct Cursor {
    const std::vector<char>& d;
    size_t at = 0;
    bool ok = true;
    template <class T> T get() {
        T v{};
        if (at + sizeof(T) > d.size()) { ok = false; return v; }
        std::memcpy(&v, d.data() + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
};
bool fail(std::string* error, const std::string& msg) {
    if (error) *error = msg;
    return false;
}
} // namespace

bool loadMeshFile(const std::string& path, std::vector<MeshData>& out, std::string* error,
                  std::vector<MeshLevel>* levels) {
    out.clear();
    if (levels) levels->clear();
    std::ifstream in(path, std::ios::binary);
    if (!in) return fail(error, "cannot open " + path);
    std::vector<char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (data.size() < 12 || std::memcmp(data.data(), "GMSH", 4) != 0) return fail(error, path + " is not a mesh file");
    Cursor c{data};
    c.at = 4;
    std::uint32_t version = c.get<std::uint32_t>();
    if (version != 1 && version != 2) return fail(error, path + ": unsupported mesh version " + std::to_string(version));
    auto readParts = [&](std::vector<MeshData>& into) {
        std::uint32_t parts = c.get<std::uint32_t>();
        for (std::uint32_t p = 0; p < parts && c.ok; ++p) {
            MeshData m;
            std::uint16_t len = c.get<std::uint16_t>();
            if (c.at + len > data.size()) { c.ok = false; break; }
            m.name.assign(data.data() + c.at, len);
            c.at += len;
            std::uint32_t n = c.get<std::uint32_t>();
            const size_t stride = 28;
            if (n % 3 != 0 || c.at + static_cast<size_t>(n) * stride > data.size()) { c.ok = false; break; }
            m.positions.resize(n * 3);
            m.normals.resize(n * 3);
            m.colors.resize(n * 4);
            for (std::uint32_t v = 0; v < n; ++v) {
                const char* r = data.data() + c.at + static_cast<size_t>(v) * stride;
                std::memcpy(&m.positions[v * 3], r, 12);
                std::memcpy(&m.normals[v * 3], r + 12, 12);
                std::memcpy(&m.colors[v * 4], r + 24, 4);
            }
            c.at += static_cast<size_t>(n) * stride;
            into.push_back(std::move(m));
        }
    };
    readParts(out);
    if (version == 2) {
        // Lighter copies for drawing far away (see tools/make_lods.py).
        std::uint32_t count = c.get<std::uint32_t>();
        for (std::uint32_t k = 0; k < count && c.ok; ++k) {
            MeshLevel level;
            level.cell = c.get<float>();
            readParts(level.meshes);
            if (level.meshes.size() != out.size()) c.ok = false;   // must match the full model part for part
            if (levels && c.ok) levels->push_back(std::move(level));
        }
    }
    if (!c.ok) {
        out.clear();
        if (levels) levels->clear();
        return fail(error, path + " is cut short or damaged");
    }
    return true;
}

} // namespace eng
