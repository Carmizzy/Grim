// Small particle effects: splashes, sparks, puffs. Each particle is one of the
// renderer's unit shapes, flying, falling and shrinking until it expires.
#pragma once
#include <cstdint>
#include <vector>
#include "math.h"
#include "renderer.h"

namespace eng {

struct Particle {
    Vec3 pos, vel;
    Vec3 prev;           // where it was at the start of the last step, for smooth drawing
    float life = 0, maxLife = 1;
    float size = 0.1f;
    Color color;
    float gravity = 0;   // metres per second per second, downward
    float drag = 0;      // fraction of speed lost per second
    Shape shape = Shape::Sphere;
};

// One burst of particles.
struct Burst {
    Vec3 at;
    int count = 16;
    float speedMin = 2, speedMax = 6;
    Vec3 direction;            // general direction (zero = all round)
    float spread = 1.0f;       // 0 = exactly along direction, 1 = all round
    float sizeMin = 0.05f, sizeMax = 0.15f;
    float lifeMin = 0.3f, lifeMax = 0.7f;
    Color color{255, 255, 255, 255}, color2{255, 255, 255, 255};  // each particle picks between these
    float gravity = 9.8f;
    float drag = 1.5f;
    Shape shape = Shape::Sphere;
    bool glow = false;         // drawn at full brightness, unshaded (fire, sparks)
};

class Particles {
public:
    std::vector<Particle> list;
    void burst(const Burst& b);
    void update(float dt);
    // Draws them alpha (0..1) of the way through the last step.
    void draw(Renderer& r, float alpha = 1.0f) const;
    void clear() { list.clear(); }

private:
    float random();  // 0..1
    std::uint32_t seed_ = 12345u;
};

} // namespace eng
