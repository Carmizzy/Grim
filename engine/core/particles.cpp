#include "particles.h"
#include <algorithm>
#include <cmath>

namespace eng {

float Particles::random() {
    seed_ = seed_ * 1664525u + 1013904223u;
    return static_cast<float>(seed_ >> 8) / static_cast<float>(1u << 24);
}

void Particles::burst(const Burst& b) {
    float dl = length(b.direction);
    Vec3 dir = dl > 1e-5f ? b.direction * (1.0f / dl) : Vec3(0, 1, 0);
    for (int i = 0; i < b.count; ++i) {
        // A random direction, then pulled toward the burst's direction.
        float z = random() * 2 - 1, a = random() * 2 * PI, r = std::sqrt(std::max(0.0f, 1 - z * z));
        Vec3 any(r * std::cos(a), z, r * std::sin(a));
        Vec3 v = dl > 1e-5f ? lerp(dir, any, b.spread) : any;
        float vl = length(v);
        v = vl > 1e-5f ? v * (1.0f / vl) : dir;
        Particle p;
        p.pos = p.prev = b.at;
        p.vel = v * lerpf(b.speedMin, b.speedMax, random());
        p.maxLife = p.life = lerpf(b.lifeMin, b.lifeMax, random());
        p.size = lerpf(b.sizeMin, b.sizeMax, random());
        float c = random();
        p.color = {static_cast<std::uint8_t>(lerpf(b.color.r, b.color2.r, c)),
                   static_cast<std::uint8_t>(lerpf(b.color.g, b.color2.g, c)),
                   static_cast<std::uint8_t>(lerpf(b.color.b, b.color2.b, c)),
                   static_cast<std::uint8_t>(b.glow ? 250 : 255)};
        p.gravity = b.gravity;
        p.drag = b.drag;
        p.shape = b.shape;
        list.push_back(p);
    }
}

void Particles::update(float dt) {
    for (Particle& p : list) {
        p.prev = p.pos;
        p.life -= dt;
        p.vel.y -= p.gravity * dt;
        p.vel = p.vel * std::max(0.0f, 1.0f - p.drag * dt);
        p.pos += p.vel * dt;
    }
    list.erase(std::remove_if(list.begin(), list.end(), [](const Particle& p) { return p.life <= 0; }), list.end());
}

void Particles::draw(Renderer& r, float alpha) const {
    for (const Particle& p : list) {
        // Shrink away over the last part of its life.
        float k = std::min(1.0f, p.life / (p.maxLife * 0.6f));
        float s = p.size * k;
        if (s < 0.004f) continue;
        r.drawShape(p.shape, Mat4::translate(lerp(p.prev, p.pos, alpha)) * Mat4::scale(Vec3(s, s, s)), p.color);
    }
}

} // namespace eng
