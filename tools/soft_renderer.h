// A small software renderer for the engine's Renderer interface: draws to an
// image in memory, no window or graphics card needed. Used by the preview tools.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "../engine/core/renderer.h"

using namespace eng;

namespace preview {

struct Tri { Vec3 p[3]; Vec3 n[3]; };

inline std::vector<Tri> unitShape(Shape s) {
    std::vector<Tri> out;
    auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 n) {
        out.push_back({{a, b, c}, {n, n, n}});
        out.push_back({{a, c, d}, {n, n, n}});
    };
    if (s == Shape::Box) {
        float h = 0.5f;
        quad({-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0, 0, 1});
        quad({h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0, 0, -1});
        quad({h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1, 0, 0});
        quad({-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-1, 0, 0});
        quad({-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {0, 1, 0});
        quad({-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
    } else if (s == Shape::Sphere) {
        const int R = 10, S = 16;
        auto pt = [&](int i, int j) {
            float th = PI * i / R, ph = 2 * PI * j / S;
            return Vec3(std::sin(th) * std::cos(ph), std::cos(th), -std::sin(th) * std::sin(ph));
        };
        for (int i = 0; i < R; ++i)
            for (int j = 0; j < S; ++j) {
                Vec3 a = pt(i, j), b = pt(i + 1, j), c = pt(i + 1, j + 1), d = pt(i, j + 1);
                out.push_back({{a * 0.5f, b * 0.5f, c * 0.5f}, {a, b, c}});
                out.push_back({{a * 0.5f, c * 0.5f, d * 0.5f}, {a, c, d}});
            }
    } else {
        const int S = 16;
        for (int j = 0; j < S; ++j) {
            float a0 = 2 * PI * j / S, a1 = 2 * PI * (j + 1) / S;
            Vec3 n0(std::cos(a0), 0, -std::sin(a0)), n1(std::cos(a1), 0, -std::sin(a1));
            Vec3 b0 = n0 * 0.5f, b1 = n1 * 0.5f, t0 = b0 + Vec3(0, 1, 0), t1 = b1 + Vec3(0, 1, 0);
            out.push_back({{b0, b1, t1}, {n0, n1, n1}});
            out.push_back({{b0, t1, t0}, {n0, n1, n0}});
            out.push_back({{Vec3(0, 1, 0), t0, t1}, {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}}});
            out.push_back({{Vec3(), b1, b0}, {{0, -1, 0}, {0, -1, 0}, {0, -1, 0}}});
        }
    }
    return out;
}

inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 norm(const Vec3& v) { float l = length(v); return l > 1e-9f ? v * (1 / l) : v; }

// Normal transform: inverse transpose of the upper 3x3.
inline void normalMatrix(const Mat4& m, float out[9]) {
    float a = m.m[0], b = m.m[4], c = m.m[8], d = m.m[1], e = m.m[5], f = m.m[9], g = m.m[2], h = m.m[6], i = m.m[10];
    float A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g;
    float D = -(b * i - c * h), E = a * i - c * g, F = -(a * h - b * g);
    float G = b * f - c * e, H = -(a * f - c * d), I = a * e - b * d;
    float det = a * A + b * B + c * C;
    float s = std::fabs(det) > 1e-12f ? 1 / det : 0;
    // rows of the inverse transpose
    out[0] = A * s; out[1] = D * s; out[2] = G * s;
    out[3] = B * s; out[4] = E * s; out[5] = H * s;
    out[6] = C * s; out[7] = F * s; out[8] = I * s;
}

class SoftRenderer : public Renderer {
public:
    int w, h;
    std::vector<float> color, depth;
    SoftRenderer(int w_, int h_) : w(w_), h(h_), color(w_ * h_ * 3), depth(w_ * h_, 1e30f) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                float t = float(y) / h;
                float* c = &color[(y * w + x) * 3];
                c[0] = 0.24f + 0.10f * t; c[1] = 0.22f + 0.10f * t; c[2] = 0.32f + 0.08f * t;
            }
        for (int s = 0; s < 3; ++s) shapes_[s] = unitShape(static_cast<Shape>(s));
    }
    void setClearColor(Color c) override { fog_ = Vec3(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f); }
    void setCamera(const Vec3& p, const Vec3& t, float fov) override { eye_ = p; target_ = t; fov_ = fov; }
    void drawShape(Shape s, const Mat4& m, Color c) override { drawTris(shapes_[static_cast<int>(s)], m, c, nullptr); }
    int uploadMesh(const MeshData& d) override { meshes_.push_back(&d); return static_cast<int>(meshes_.size() - 1); }
    void releaseMesh(int) override {}
    void drawMesh(int handle, const Mat4& m, Color tint) override {
        const MeshData& d = *meshes_[handle];
        std::vector<Tri> tris(d.vertexCount() / 3);
        for (size_t t = 0; t < tris.size(); ++t)
            for (int k = 0; k < 3; ++k) {
                size_t v = t * 3 + k;
                tris[t].p[k] = {d.positions[v * 3], d.positions[v * 3 + 1], d.positions[v * 3 + 2]};
                tris[t].n[k] = {d.normals[v * 3], d.normals[v * 3 + 1], d.normals[v * 3 + 2]};
            }
        drawTris(tris, m, tint, &d.colors);
    }
    void drawText(const std::string&, int, int, int, Color) override {}
    void drawRect(int x, int y, int rw, int rh, Color c) override {
        float a = c.a / 255.0f;
        for (int yy = std::max(0, y); yy < std::min(h, y + rh); ++yy)
            for (int xx = std::max(0, x); xx < std::min(w, x + rw); ++xx) {
                float* o = &color[(yy * w + xx) * 3];
                o[0] = o[0] * (1 - a) + c.r / 255.0f * a;
                o[1] = o[1] * (1 - a) + c.g / 255.0f * a;
                o[2] = o[2] * (1 - a) + c.b / 255.0f * a;
            }
    }
    bool project(const Vec3& p, float& sx, float& sy) const override {
        Vec3 fwd = norm(target_ - eye_), right = norm(cross(fwd, Vec3(0, 1, 0))), up = cross(right, fwd);
        Vec3 v = p - eye_;
        float z = dot(v, fwd);
        if (z < 0.05f) return false;
        float f = 1.0f / std::tan(radians(fov_) * 0.5f);
        sx = w * 0.5f + dot(v, right) / z * f * h * 0.5f;
        sy = h * 0.5f - dot(v, up) / z * f * h * 0.5f;
        return true;
    }
    // Lights the scene with a sky gradient again, for drawing another frame.
    void clearFrame() {
        std::fill(depth.begin(), depth.end(), 1e30f);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                float t = float(y) / h;
                float* c = &color[(y * w + x) * 3];
                c[0] = 0.24f + 0.10f * t; c[1] = 0.22f + 0.10f * t; c[2] = 0.32f + 0.08f * t;
            }
    }
    bool writePPM(const char* path) const {
        FILE* f = std::fopen(path, "wb");
        if (!f) return false;
        std::fprintf(f, "P6 %d %d 255\n", w, h);
        for (float v : color) std::fputc(static_cast<int>(std::min(1.0f, std::max(0.0f, v)) * 255.0f + 0.5f), f);
        std::fclose(f);
        return true;
    }
    int screenWidth() const override { return w; }
    int screenHeight() const override { return h; }

private:
    std::vector<Tri> shapes_[3];
    std::vector<const MeshData*> meshes_;
    Vec3 eye_, target_;
    Vec3 fog_{0.26f, 0.23f, 0.38f};
    float fov_ = 40;

    void drawTris(const std::vector<Tri>& tris, const Mat4& m, Color tint, const std::vector<std::uint8_t>* vcol) {
        Vec3 fwd = norm(target_ - eye_), right = norm(cross(fwd, Vec3(0, 1, 0))), up = cross(right, fwd);
        float f = 1.0f / std::tan(radians(fov_) * 0.5f);
        float nm[9];
        normalMatrix(m, nm);
        Vec3 sun = norm(Vec3(0.45f, 0.85f, 0.30f));
        for (size_t t = 0; t < tris.size(); ++t) {
            float sx[3], sy[3], sz[3];
            Vec3 lit[3];
            bool behind = false;
            for (int k = 0; k < 3; ++k) {
                Vec3 p = m.transformPoint(tris[t].p[k]);
                Vec3 v = p - eye_;
                float z = dot(v, fwd);
                if (z < 0.05f) { behind = true; break; }
                sx[k] = w * 0.5f + dot(v, right) / z * f * h * 0.5f;
                sy[k] = h * 0.5f - dot(v, up) / z * f * h * 0.5f;
                sz[k] = z;
                const Vec3& n0 = tris[t].n[k];
                Vec3 n = norm({nm[0] * n0.x + nm[1] * n0.y + nm[2] * n0.z, nm[3] * n0.x + nm[4] * n0.y + nm[5] * n0.z,
                               nm[6] * n0.x + nm[7] * n0.y + nm[8] * n0.z});
                float r = tint.r / 255.f, g = tint.g / 255.f, b = tint.b / 255.f;
                bool glow = tint.a < 252;
                if (vcol) {
                    size_t v4 = (t * 3 + k) * 4;
                    r *= (*vcol)[v4] / 255.f; g *= (*vcol)[v4 + 1] / 255.f; b *= (*vcol)[v4 + 2] / 255.f;
                    glow = glow || (*vcol)[v4 + 3] < 252;
                }
                // The same look as the game's shader (engine/platform/raylib_platform.cpp).
                float fog = std::min(1.0f, std::max(0.0f, (z - 20.0f) / 55.0f)) * 0.55f;
                if (glow) {
                    lit[k] = lerp(Vec3(r, g, b) * 1.06f, fog_, fog * 0.6f);
                } else {
                    Vec3 view = norm(eye_ - p);
                    float wrapped = std::max(0.0f, (dot(n, sun) + 0.25f) / 1.25f);
                    float sky = 0.5f + 0.5f * n.y;
                    float rim = std::pow(1.0f - std::max(0.0f, dot(n, view)), 3.0f) * std::max(0.0f, 1.0f - std::fabs(n.y));
                    Vec3 c = Vec3(r, g, b) * (0.28f + 0.25f * sky + 0.60f * wrapped) + Vec3(0.42f, 0.36f, 0.62f) * (rim * 0.32f);
                    lit[k] = lerp(c, fog_, fog);
                }
            }
            if (behind) continue;
            float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
            if (area >= 0) continue;  // back face (counter-clockwise in world is clockwise here: y is flipped)
            int x0 = std::max(0, (int)std::floor(std::min({sx[0], sx[1], sx[2]})));
            int x1 = std::min(w - 1, (int)std::ceil(std::max({sx[0], sx[1], sx[2]})));
            int y0 = std::max(0, (int)std::floor(std::min({sy[0], sy[1], sy[2]})));
            int y1 = std::min(h - 1, (int)std::ceil(std::max({sy[0], sy[1], sy[2]})));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    float px = x + 0.5f, py = y + 0.5f;
                    float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area;
                    float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area;
                    float w2 = 1 - w0 - w1;
                    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                    float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
                    float& d = depth[y * w + x];
                    if (z >= d) continue;
                    d = z;
                    Vec3 c = lit[0] * w0 + lit[1] * w1 + lit[2] * w2;
                    float* o = &color[(y * w + x) * 3];
                    o[0] = c.x; o[1] = c.y; o[2] = c.z;
                }
        }
    }
};

} // namespace preview
