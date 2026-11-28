// Abstract drawing interface. Games draw through this and never touch the
// graphics library, so the platform layer can be replaced without changing games.
#pragma once
#include <string>
#include "math.h"
#include "mesh.h"

namespace eng {

// Unit shapes: Box is 1x1x1 centred on the origin, Sphere has diameter 1 centred
// on the origin, Cylinder has diameter 1 and runs from y=0 to y=1.
enum class Shape { Box, Sphere, Cylinder };

class Renderer {
public:
    Renderer() : id_(nextId()) {}
    virtual ~Renderer() = default;
    // Unique for every renderer ever made, so meshes uploaded to one are never
    // mistaken for another's (even one created later at the same address).
    unsigned id() const { return id_; }
    virtual void setClearColor(Color c) = 0;
    virtual void setCamera(const Vec3& position, const Vec3& target, float fovDegrees) = 0;
    // A colour with alpha below 252 is drawn glowing: full brightness, unshaded.
    // The same goes for a mesh vertex colour, or a mesh's tint.
    virtual void drawShape(Shape shape, const Mat4& transform, Color color) = 0;
    // Hands a mesh to the graphics card. Returns a handle for drawMesh, or -1.
    virtual int uploadMesh(const MeshData& mesh) = 0;
    virtual void releaseMesh(int handle) = 0;
    // Draws an uploaded mesh. tint multiplies the mesh's own colours.
    virtual void drawMesh(int handle, const Mat4& transform, Color tint) = 0;
    // 2D, on top of the 3D scene, in the order they are called. Alpha blends.
    virtual void drawText(const std::string& text, int x, int y, int size, Color color) = 0;
    virtual void drawRect(int x, int y, int w, int h, Color color) = 0;
    // Where a 3D point appears on screen. Returns false if it is behind the camera.
    virtual bool project(const Vec3& world, float& x, float& y) const = 0;
    virtual int screenWidth() const = 0;
    virtual int screenHeight() const = 0;

private:
    static unsigned nextId() { static unsigned n = 0; return ++n; }
    unsigned id_;
};

} // namespace eng
