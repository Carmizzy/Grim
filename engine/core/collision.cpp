#include "collision.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstdint>
#include <sstream>

namespace eng {

namespace {
// Boxes must sink into each other by more than this to count as overlapping.
// It stops a box resting exactly on a surface from registering as inside it.
const float kSkin = 1e-4f;
// Largest distance moved in one sub-step, so fast objects cannot skip thin boxes.
const float kMaxStep = 0.2f;

bool spans(const Vec3& pos, const Vec3& half, const Solid& s) {   // overlaps it up and down
    return pos.y - half.y < s.ymax - kSkin && pos.y + half.y > s.ymin + kSkin;
}

// Pushes a round footprint (radius r) at pos out of the solids it has gone
// into, sideways. Returns whether it touched any.
bool pushOut(Vec3& pos, const Vec3& half, float r, const std::vector<Solid>& solids) {
    bool hit = false;
    for (int pass = 0; pass < 3; ++pass) {
        bool moved = false;
        for (const Solid& s : solids) {
            if (!spans(pos, half, s)) continue;
            if (pos.x + r < s.minX || pos.x - r > s.maxX || pos.z + r < s.minZ || pos.z - r > s.maxZ) continue;
            float nx, nz;
            float d = s.nearest(pos.x, pos.z, nx, nz);
            bool in = s.inside(pos.x, pos.z);
            if (!in && d >= r - kSkin) continue;
            float dx = pos.x - nx, dz = pos.z - nz;
            float len = std::sqrt(dx * dx + dz * dz);
            if (len < 1e-6f) continue;
            // Outside: out to r from the outline. Inside (only if it was
            // already in): back out through the nearest side.
            float push = in ? -(r + d) : (r - d);
            pos.x += dx / len * push;
            pos.z += dz / len * push;
            hit = moved = true;
        }
        if (!moved) break;
    }
    return hit;
}

// Height-map ground: can a round footprint (radius r) stand at pos? Not on
// a blocked square, nor where the floor rises more than a step above its feet.
bool groundAllows(const Heightfield& g, const Vec3& pos, float r, float feet) {
    static const float ring[9][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1},
                                     {0.7071f, 0.7071f}, {-0.7071f, 0.7071f}, {0.7071f, -0.7071f}, {-0.7071f, -0.7071f}};
    for (const auto& o : ring) {
        float x = pos.x + o[0] * r, z = pos.z + o[1] * r, y;
        if (g.blockedAt(x, z) || !g.floorAt(x, z, y) || y > feet + g.step) return false;
    }
    return true;
}

// The highest floor under a round footprint (its middle and four points
// round it), or false if there is none.
bool groundUnder(const Heightfield& g, const Vec3& pos, float r, float& out) {
    static const float pts[5][2] = {{0, 0}, {0.6f, 0}, {-0.6f, 0}, {0, 0.6f}, {0, -0.6f}};
    bool found = false;
    for (const auto& o : pts) {
        float y;
        if (g.floorAt(pos.x + o[0] * r, pos.z + o[1] * r, y) && (!found || y > out)) { out = y; found = true; }
    }
    return found;
}

bool overlaps(const Vec3& pos, const Vec3& half, const AABB& b) {
    return std::fabs(pos.x - b.center.x) < half.x + b.half.x - kSkin &&
           std::fabs(pos.y - b.center.y) < half.y + b.half.y - kSkin &&
           std::fabs(pos.z - b.center.z) < half.z + b.half.z - kSkin;
}
} // namespace

MoveResult CollisionWorld::moveBox(Vec3& pos, const Vec3& half, const Vec3& delta, int ignorePlatform) const {
    MoveResult result;
    float biggest = std::max({std::fabs(delta.x), std::fabs(delta.y), std::fabs(delta.z)});
    int steps = std::max(1, static_cast<int>(std::ceil(biggest / kMaxStep)));
    Vec3 d = delta * (1.0f / static_cast<float>(steps));
    // Static boxes and platforms are the same shape. The platform a rider is
    // being carried on is skipped: it has already moved, and he is being
    // moved with it, so it must not count as a wall in his way.
    auto eachBox = [&](auto&& fn) {
        for (const AABB& b : boxes) fn(b);
        for (int i = 0; i < static_cast<int>(platforms.size()); ++i) {
            if (i == ignorePlatform) continue;
            const MovingPlatform& p = platforms[static_cast<size_t>(i)];
            fn(AABB{p.center, p.half});
        }
    };

    for (int s = 0; s < steps; ++s) {
        // One axis at a time: move, then push back out of anything entered.
        float r = std::max(half.x, half.z);
        bool hf = !ground.empty();
        if (d.x != 0) {
            float was = pos.x;
            pos.x += d.x;
            if (hf && !groundAllows(ground, pos, r, pos.y - half.y)) {
                pos.x = was;
                result.hitWall = true;
            }
            eachBox([&](const AABB& b) {
                if (overlaps(pos, half, b)) {
                    pos.x = d.x > 0 ? b.center.x - b.half.x - half.x : b.center.x + b.half.x + half.x;
                    result.hitWall = true;
                }
            });
        }
        if (d.z != 0) {
            float was = pos.z;
            pos.z += d.z;
            if (hf && !groundAllows(ground, pos, r, pos.y - half.y)) {
                pos.z = was;
                result.hitWall = true;
            }
            eachBox([&](const AABB& b) {
                if (overlaps(pos, half, b)) {
                    pos.z = d.z > 0 ? b.center.z - b.half.z - half.z : b.center.z + b.half.z + half.z;
                    result.hitWall = true;
                }
            });
        }
        if ((d.x != 0 || d.z != 0) && !solids.empty() && pushOut(pos, half, std::max(half.x, half.z), solids))
            result.hitWall = true;
        if (d.y != 0) {
            pos.y += d.y;
            float gy;
            if (hf && groundUnder(ground, pos, r, gy)) {
                float feet = pos.y - half.y;
                // On or into the floor: stand on it. Coming down just above it
                // (walking down a slope or a step): keep to it.
                if (feet < gy || (d.y < 0 && feet < gy + 0.2f)) {
                    pos.y = gy + half.y;
                    if (d.y <= 0) result.hitGround = true;
                }
            }
            for (const Solid& sd : solids)
                if (spans(pos, half, sd) && sd.touches(pos.x, pos.z, r, kSkin)) {
                    if (d.y > 0) {
                        pos.y = sd.ymin - half.y;
                        result.hitCeiling = true;
                    } else {
                        pos.y = sd.ymax + half.y;
                        result.hitGround = true;
                    }
                }
            eachBox([&](const AABB& b) {
                if (overlaps(pos, half, b)) {
                    if (d.y > 0) {
                        pos.y = b.center.y - b.half.y - half.y;
                        result.hitCeiling = true;
                    } else {
                        pos.y = b.center.y + b.half.y + half.y;
                        result.hitGround = true;
                    }
                }
            });
        }
    }
    return result;
}

bool CollisionWorld::groundBelow(const Vec3& pos, const Vec3& half, float& outY) const {
    bool found = false;
    float feet = pos.y - half.y;
    for (const AABB& b : boxes) {
        if (std::fabs(pos.x - b.center.x) >= half.x + b.half.x) continue;
        if (std::fabs(pos.z - b.center.z) >= half.z + b.half.z) continue;
        float top = b.center.y + b.half.y;
        if (top > feet + 0.05f) continue;
        if (!found || top > outY) { outY = top; found = true; }
    }
    float r = std::max(half.x, half.z);
    float gy;
    if (!ground.empty() && groundUnder(ground, pos, r, gy) && gy <= feet + 0.05f && (!found || gy > outY)) {
        outY = gy;
        found = true;
    }
    for (const Solid& s : solids) {
        if (s.ymax > feet + 0.05f || !s.touches(pos.x, pos.z, r)) continue;
        if (!found || s.ymax > outY) { outY = s.ymax; found = true; }
    }
    for (const MovingPlatform& p : platforms) {
        if (std::fabs(pos.x - p.center.x) >= half.x + p.half.x) continue;
        if (std::fabs(pos.z - p.center.z) >= half.z + p.half.z) continue;
        float top = p.center.y + p.half.y;
        if (top > feet + 0.05f) continue;
        if (!found || top > outY) { outY = top; found = true; }
    }
    return found;
}

bool CollisionWorld::solidAt(const Vec3& p) const {
    float gy;
    if (!ground.empty() && ground.floorAt(p.x, p.z, gy)) {
        if (p.y < gy) return true;                                       // under the floor
        if (ground.blockedAt(p.x, p.z) && p.y < gy + 1.7f) return true;  // in a wall or a tree
    }
    for (const AABB& b : boxes)
        if (std::fabs(p.x - b.center.x) < b.half.x && std::fabs(p.y - b.center.y) < b.half.y &&
            std::fabs(p.z - b.center.z) < b.half.z) return true;
    for (const MovingPlatform& plat : platforms)
        if (std::fabs(p.x - plat.center.x) < plat.half.x && std::fabs(p.y - plat.center.y) < plat.half.y &&
            std::fabs(p.z - plat.center.z) < plat.half.z) return true;
    for (const Solid& s : solids)
        if (p.y > s.ymin && p.y < s.ymax && p.x >= s.minX && p.x <= s.maxX && p.z >= s.minZ && p.z <= s.maxZ &&
            s.inside(p.x, p.z)) return true;
    return false;
}

float CollisionWorld::clearTo(const Vec3& a, const Vec3& b) const {
    float len = length(b - a);
    int steps = std::max(1, static_cast<int>(std::ceil(len / 0.05f)));
    for (int i = 1; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        if (solidAt(a + (b - a) * t)) return static_cast<float>(i - 1) / static_cast<float>(steps);
    }
    return 1.0f;
}

// --- Solids.

void Solid::finish() {
    minX = minZ = 1e30f;
    maxX = maxZ = -1e30f;
    for (const Edge& e : edges) {
        minX = std::min({minX, e.x1, e.x2});
        maxX = std::max({maxX, e.x1, e.x2});
        minZ = std::min({minZ, e.z1, e.z2});
        maxZ = std::max({maxZ, e.z1, e.z2});
    }
}

bool Solid::inside(float x, float z) const {
    // Count the outline's edges crossed going from (x, z) toward +x.
    bool in = false;
    for (const Edge& e : edges) {
        if ((e.z1 > z) == (e.z2 > z)) continue;
        float cx = e.x1 + (z - e.z1) * (e.x2 - e.x1) / (e.z2 - e.z1);
        if (cx > x) in = !in;
    }
    return in;
}

float Solid::nearest(float x, float z, float& nx, float& nz) const {
    float best = 1e30f;
    nx = x;
    nz = z;
    for (const Edge& e : edges) {
        float ex = e.x2 - e.x1, ez = e.z2 - e.z1;
        float l2 = ex * ex + ez * ez;
        float t = l2 > 0 ? clampf(((x - e.x1) * ex + (z - e.z1) * ez) / l2, 0, 1) : 0;
        float px = e.x1 + ex * t, pz = e.z1 + ez * t;
        float d2 = (x - px) * (x - px) + (z - pz) * (z - pz);
        if (d2 < best) { best = d2; nx = px; nz = pz; }
    }
    return std::sqrt(best);
}

bool Solid::touches(float x, float z, float r, float skin) const {
    if (x + r < minX || x - r > maxX || z + r < minZ || z - r > maxZ) return false;
    if (inside(x, z)) return true;
    float nx, nz;
    return nearest(x, z, nx, nz) < r - skin;
}

bool CollisionWorld::loadSolids(const std::string& path, std::string* error) {
    std::ifstream f(path);
    if (!f) {
        if (error) *error = "cannot open " + path;
        return false;
    }
    std::string line;
    int n = 0;
    bool have = false;
    Solid cur;
    auto flush = [&]() {
        if (have) {
            cur.finish();
            solids.push_back(cur);
        }
        cur = Solid();
        have = false;
    };
    while (std::getline(f, line)) {
        ++n;
        std::istringstream in(line.substr(0, line.find('#')));
        std::string k;
        if (!(in >> k)) continue;
        if (k == "solid") {
            flush();
            if (!(in >> cur.ymin >> cur.ymax)) {
                if (error) *error = path + " line " + std::to_string(n) + ": solid needs YMIN YMAX";
                return false;
            }
            have = true;
        } else if (k == "edge") {
            Solid::Edge e{};
            if (!have || !(in >> e.x1 >> e.z1 >> e.x2 >> e.z2)) {
                if (error) *error = path + " line " + std::to_string(n) + ": edge needs X1 Z1 X2 Z2 after a solid";
                return false;
            }
            cur.edges.push_back(e);
        } else {
            if (error) *error = path + " line " + std::to_string(n) + ": unknown keyword '" + k + "'";
            return false;
        }
    }
    flush();
    return true;
}

} // namespace eng

namespace eng {

bool Heightfield::floorAt(float x, float z, float& y) const {
    int ix = static_cast<int>(std::floor((x - x0) / cell)), iz = static_cast<int>(std::floor((z - z0) / cell));
    if (ix < 0 || iz < 0 || ix >= nx || iz >= nz) return false;
    float v = floor[static_cast<size_t>(iz) * static_cast<size_t>(nx) + static_cast<size_t>(ix)];
    if (std::isnan(v)) return false;
    y = v;
    return true;
}

bool Heightfield::blockedAt(float x, float z) const {
    int ix = static_cast<int>(std::floor((x - x0) / cell)), iz = static_cast<int>(std::floor((z - z0) / cell));
    if (ix < 0 || iz < 0 || ix >= nx || iz >= nz) return true;
    return blocked[static_cast<size_t>(iz) * static_cast<size_t>(nx) + static_cast<size_t>(ix)] != 0;
}

bool CollisionWorld::loadHeightfield(const std::string& path, std::string* error) {
    std::ifstream f(path, std::ios::binary);
    auto fail = [&](const std::string& why) {
        if (error) *error = path + ": " + why;
        return false;
    };
    if (!f) return fail("cannot open");
    char magic[4];
    int32_t n[2];
    float v[4];
    if (!f.read(magic, 4) || std::string(magic, 4) != "GHF1") return fail("not a ground file (GHF1)");
    if (!f.read(reinterpret_cast<char*>(n), sizeof n) || !f.read(reinterpret_cast<char*>(v), sizeof v)) return fail("cut short");
    if (n[0] <= 0 || n[1] <= 0 || n[0] > 20000 || n[1] > 20000 || !(v[2] > 0)) return fail("bad size");
    Heightfield g;
    g.nx = n[0];
    g.nz = n[1];
    g.x0 = v[0];
    g.z0 = v[1];
    g.cell = v[2];
    g.step = v[3];
    size_t count = static_cast<size_t>(g.nx) * static_cast<size_t>(g.nz);
    g.floor.resize(count);
    g.blocked.resize(count);
    if (!f.read(reinterpret_cast<char*>(g.floor.data()), static_cast<std::streamsize>(count * sizeof(float))) ||
        !f.read(reinterpret_cast<char*>(g.blocked.data()), static_cast<std::streamsize>(count)))
        return fail("cut short");
    ground = std::move(g);
    return true;
}

void MovingPlatform::reset() {
    center = points.empty() ? Vec3() : points.front();
    prevCenter = center;
    delta = {};
    velocity = {};
    leg = 0;
    dir = 1;
    along = 0;
    wait = 0;
}

void MovingPlatform::advance(float dt) {
    Vec3 start = center;
    delta = {};
    velocity = {};
    if (points.size() < 2 || speed <= 1e-6f || dt <= 0) return;
    float left = dt;
    // A step can finish a leg, wait out a pause, and start the next leg.
    // The guard stops a path of zero-length legs from spinning forever.
    for (int guard = 0; guard < 16 && left > 1e-8f; ++guard) {
        if (wait > 0) {
            float use = wait < left ? wait : left;
            wait -= use;
            left -= use;
            continue;
        }
        int last = static_cast<int>(points.size()) - 1;
        int next = leg + dir;
        if (next < 0 || next > last) {
            dir = -dir;
            next = leg + dir;
            if (next < 0 || next > last) break;
        }
        Vec3 a = points[static_cast<size_t>(leg)];
        Vec3 b = points[static_cast<size_t>(next)];
        Vec3 ab = b - a;
        float len = length(ab);
        if (len < 1e-5f) {
            leg = next;
            along = 0;
            if (next == 0 || next == last) dir = next == 0 ? 1 : -1;
            wait = pause;
            continue;
        }
        float remain = len - along;
        if (remain < 0) remain = 0;
        if (speed * left < remain) {
            along += speed * left;
            center = a + ab * (along / len);
            left = 0;
        } else {
            left -= remain / speed;
            center = b;
            along = 0;
            leg = next;
            // Ends turn around after the pause. Middle points keep going.
            if (next == 0 || next == last) dir = next == 0 ? 1 : -1;
            wait = pause;
        }
    }
    delta = center - start;
    velocity = delta * (1.0f / dt);
}

void CollisionWorld::holdPlatforms() {
    for (MovingPlatform& p : platforms) p.prevCenter = p.center;
}

int CollisionWorld::platformUnder(const Vec3& pos, const Vec3& half) const {
    int found = -1;
    float best = 0;
    float feet = pos.y - half.y;
    for (int i = 0; i < static_cast<int>(platforms.size()); ++i) {
        const MovingPlatform& p = platforms[static_cast<size_t>(i)];
        float top = p.center.y + p.half.y;
        // Above his feet: he is not standing on it. Too far below: it is a
        // lower floor, not the one holding him this step.
        if (top > feet + 0.05f || feet - top > 0.08f) continue;
        if (std::fabs(pos.x - p.center.x) >= half.x + p.half.x) continue;
        if (std::fabs(pos.z - p.center.z) >= half.z + p.half.z) continue;
        if (found >= 0 && top <= best) continue;
        best = top;
        found = i;
    }
    return found;
}

PlatformRide CollisionWorld::stepPlatforms(float dt, const Vec3& pos, const Vec3& half, bool grounded) {
    PlatformRide ride;
    if (grounded) ride.index = platformUnder(pos, half);
    for (MovingPlatform& p : platforms) {
        p.prevCenter = p.center;
        p.advance(dt);
    }
    if (ride.index >= 0) {
        const MovingPlatform& p = platforms[static_cast<size_t>(ride.index)];
        ride.riding = true;
        ride.delta = p.delta;
        ride.velocity = p.velocity;
    }
    return ride;
}

void CollisionWorld::pushOutOfPlatforms(Vec3& pos, const Vec3& half) const {
    // A few passes: leaving one platform can leave him inside another.
    for (int pass = 0; pass < 3; ++pass) {
        bool any = false;
        for (int i = 0; i < static_cast<int>(platforms.size()); ++i) {
            const MovingPlatform& p = platforms[static_cast<size_t>(i)];
            AABB b{p.center, p.half};
            if (!overlaps(pos, half, b)) continue;
            float dx = (half.x + b.half.x) - std::fabs(pos.x - b.center.x);
            float dy = (half.y + b.half.y) - std::fabs(pos.y - b.center.y);
            float dz = (half.z + b.half.z) - std::fabs(pos.z - b.center.z);
            // Out along the shallowest overlap, so a brush on the side
            // shoves him sideways and a rise from below lifts him.
            Vec3 push;
            if (dx <= dy && dx <= dz) push.x = pos.x >= b.center.x ? dx : -dx;
            else if (dy <= dz) push.y = pos.y >= b.center.y ? dy : -dy;
            else push.z = pos.z >= b.center.z ? dz : -dz;
            moveBox(pos, half, push, i);
            any = true;
        }
        if (!any) break;
    }
}

} // namespace eng
