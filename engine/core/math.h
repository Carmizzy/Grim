// Core math types. No dependencies beyond the C++ standard library.
#pragma once
#include <cmath>
#include <cstdint>

namespace eng {

constexpr float PI = 3.14159265358979f;
inline float radians(float deg) { return deg * (PI / 180.0f); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
// Wraps an angle in radians into [-PI, PI].
inline float wrapAngle(float a) {
    while (a > PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }

struct Color {
    std::uint8_t r = 255, g = 255, b = 255, a = 255;
};

// 4x4 matrix, column-major (same element order as OpenGL: m[12..14] is translation).
struct Mat4 {
    float m[16];

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }
    static Mat4 translate(const Vec3& t) {
        Mat4 r = identity();
        r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
        return r;
    }
    static Mat4 scale(const Vec3& s) {
        Mat4 r = identity();
        r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
        return r;
    }
    static Mat4 rotX(float a) {
        Mat4 r = identity();
        float c = std::cos(a), s = std::sin(a);
        r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
        return r;
    }
    static Mat4 rotY(float a) {
        Mat4 r = identity();
        float c = std::cos(a), s = std::sin(a);
        r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
        return r;
    }
    static Mat4 rotZ(float a) {
        Mat4 r = identity();
        float c = std::cos(a), s = std::sin(a);
        r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
        return r;
    }
    // Rotation from euler angles in degrees, applied roll (z), then pitch (x), then yaw (y).
    static Mat4 euler(const Vec3& deg) {
        return rotY(radians(deg.y)) * rotX(radians(deg.x)) * rotZ(radians(deg.z));
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row) {
                float sum = 0;
                for (int k = 0; k < 4; ++k) sum += m[k * 4 + row] * b.m[c * 4 + k];
                r.m[c * 4 + row] = sum;
            }
        return r;
    }
    Vec3 transformPoint(const Vec3& p) const {
        return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
    }
};

// Rotation as a unit quaternion. Used to blend between animation poses: it
// always turns the short way, whatever angles the poses were written with.
struct Quat {
    float w = 1, x = 0, y = 0, z = 0;

    static Quat axisAngle(const Vec3& axis, float a) {
        float s = std::sin(a * 0.5f);
        return {std::cos(a * 0.5f), axis.x * s, axis.y * s, axis.z * s};
    }
    Quat operator*(const Quat& b) const {
        return {w * b.w - x * b.x - y * b.y - z * b.z,
                w * b.x + x * b.w + y * b.z - z * b.y,
                w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w};
    }
    // Same rotation as Mat4::euler: roll (z), then pitch (x), then yaw (y), degrees.
    static Quat euler(const Vec3& deg) {
        return axisAngle({0, 1, 0}, radians(deg.y)) * axisAngle({1, 0, 0}, radians(deg.x)) *
               axisAngle({0, 0, 1}, radians(deg.z));
    }
    Mat4 toMat4() const {
        Mat4 r = Mat4::identity();
        float xx = x * x, yy = y * y, zz = z * z, xy = x * y, xz = x * z, yz = y * z, wx = w * x, wy = w * y, wz = w * z;
        r.m[0] = 1 - 2 * (yy + zz); r.m[1] = 2 * (xy + wz);     r.m[2] = 2 * (xz - wy);
        r.m[4] = 2 * (xy - wz);     r.m[5] = 1 - 2 * (xx + zz); r.m[6] = 2 * (yz + wx);
        r.m[8] = 2 * (xz + wy);     r.m[9] = 2 * (yz - wx);     r.m[10] = 1 - 2 * (xx + yy);
        return r;
    }
    // The rotation in a transform (any scale is divided out).
    static Quat fromMat4(const Mat4& t) {
        float c[3][3];
        for (int col = 0; col < 3; ++col) {
            float n = std::sqrt(t.m[col * 4] * t.m[col * 4] + t.m[col * 4 + 1] * t.m[col * 4 + 1] +
                                t.m[col * 4 + 2] * t.m[col * 4 + 2]);
            n = n > 1e-8f ? n : 1.0f;
            for (int row = 0; row < 3; ++row) c[col][row] = t.m[col * 4 + row] / n;
        }
        // c[col][row]: the matrix entry at row, col.
        float tr = c[0][0] + c[1][1] + c[2][2];
        Quat q;
        if (tr > 0) {
            float s = std::sqrt(tr + 1.0f) * 2;
            q = {0.25f * s, (c[1][2] - c[2][1]) / s, (c[2][0] - c[0][2]) / s, (c[0][1] - c[1][0]) / s};
        } else if (c[0][0] > c[1][1] && c[0][0] > c[2][2]) {
            float s = std::sqrt(1.0f + c[0][0] - c[1][1] - c[2][2]) * 2;
            q = {(c[1][2] - c[2][1]) / s, 0.25f * s, (c[1][0] + c[0][1]) / s, (c[2][0] + c[0][2]) / s};
        } else if (c[1][1] > c[2][2]) {
            float s = std::sqrt(1.0f + c[1][1] - c[0][0] - c[2][2]) * 2;
            q = {(c[2][0] - c[0][2]) / s, (c[1][0] + c[0][1]) / s, 0.25f * s, (c[2][1] + c[1][2]) / s};
        } else {
            float s = std::sqrt(1.0f + c[2][2] - c[0][0] - c[1][1]) * 2;
            q = {(c[0][1] - c[1][0]) / s, (c[2][0] + c[0][2]) / s, (c[2][1] + c[1][2]) / s, 0.25f * s};
        }
        return q;
    }
};

// Blends from a to b by t (0..1) along the shortest path.
inline Quat slerp(Quat a, Quat b, float t) {
    float d = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (d < 0) { b = {-b.w, -b.x, -b.y, -b.z}; d = -d; }
    float wa, wb;
    if (d > 0.9995f) {
        wa = 1 - t; wb = t;
    } else {
        float th = std::acos(d), s = std::sin(th);
        wa = std::sin((1 - t) * th) / s;
        wb = std::sin(t * th) / s;
    }
    Quat r{wa * a.w + wb * b.w, wa * a.x + wb * b.x, wa * a.y + wb * b.y, wa * a.z + wb * b.z};
    float n = std::sqrt(r.w * r.w + r.x * r.x + r.y * r.y + r.z * r.z);
    return {r.w / n, r.x / n, r.y / n, r.z / n};
}

} // namespace eng
