// Collision against a world of axis-aligned boxes and upright solids (a map's
// collision: any outline seen from above, flat top and bottom, straight sides).
#pragma once
#include <string>
#include <vector>
#include "math.h"

namespace eng {

struct AABB {
    Vec3 center;
    Vec3 half; // half the size on each axis
};

struct MoveResult {
    bool hitGround = false;
    bool hitCeiling = false;
    bool hitWall = false;
};

// An upright solid: everything inside its outline between ymin and ymax. The
// outline is a set of edges seen from above (x, z); it may have holes, like a
// ring of wall. Things moving through the world are treated as round seen
// from above (radius = their half-width), so they slide smoothly round curves.
struct Solid {
    struct Edge { float x1, z1, x2, z2; };
    float ymin = 0, ymax = 0;
    std::vector<Edge> edges;
    float minX = 0, maxX = 0, minZ = 0, maxZ = 0;   // the outline's bounds (call finish())

    void finish();
    bool inside(float x, float z) const;                  // within the outline
    // Distance from (x, z) to the outline and the nearest point on it.
    float nearest(float x, float z, float& nx, float& nz) const;
    // Whether a circle at (x, z) of radius r reaches into the outline by more than skin.
    bool touches(float x, float z, float r, float skin = 0) const;
};

// Ground made from a map with no collision mesh (tools/blend_heightfield.py):
// the floor's height in each square of a grid seen from above, and which
// squares are blocked (walls, furniture, the sea: anywhere with no floor).
// Movers walk up rises no higher than step, follow the floor down slopes,
// and are stopped by blocked squares and higher rises.
struct Heightfield {
    int nx = 0, nz = 0;
    float x0 = 0, z0 = 0, cell = 1, step = 0.5f;
    std::vector<float> floor;           // NaN where there is none
    std::vector<unsigned char> blocked;

    bool empty() const { return nx == 0; }
    // The floor's height at (x, z); false off the grid or where there is none.
    bool floorAt(float x, float z, float& y) const;
    // Blocked (or off the grid, or no floor).
    bool blockedAt(float x, float z) const;
};

class CollisionWorld {
public:
    std::vector<AABB> boxes;
    std::vector<Solid> solids;
    Heightfield ground;

    // Reads ground from a .hf file (from tools/blend_heightfield.py).
    bool loadHeightfield(const std::string& path, std::string* error = nullptr);

    // Reads solids from a collision file (from tools/blend_collision.py):
    //   solid YMIN YMAX, then its edges: edge X1 Z1 X2 Z2. Adds them to solids.
    bool loadSolids(const std::string& path, std::string* error = nullptr);

    // Moves a box (centre pos, half-size half) by delta, stopping at solid boxes.
    // pos is updated in place.
    MoveResult moveBox(Vec3& pos, const Vec3& half, const Vec3& delta) const;

    // Finds the highest surface directly beneath the box's footprint.
    // Returns false if there is nothing below.
    bool groundBelow(const Vec3& pos, const Vec3& half, float& outY) const;

    // Whether a point is inside anything solid.
    bool solidAt(const Vec3& p) const;
    // How far along the line from a to b (0..1) it first goes into something
    // solid, or 1 if it does not (checked every few centimetres). For keeping
    // the camera out of walls.
    float clearTo(const Vec3& a, const Vec3& b) const;
};

} // namespace eng
