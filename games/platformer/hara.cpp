// Hara, Grim's sidekick: riding on his shoulder, hopping off while he rolls,
// and her fireballs.
#include "reaper_scene.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace eng;

void ReaperScene::haraPlayOnce(const char* anim) {
    int a = hara_.rig.findAnim(anim);
    if (a < 0) return;
    haraAnim_.play(anim, true);
    haraBusy_ = hara_.rig.anims[a].duration;
}

Mat4 ReaperScene::haraTransform(const Mat4& grimRoot) const {
    // On his shoulder she rides the torso, but only partly turns with it, so a
    // big swing rocks her rather than throwing her round.
    Mat4 torso = torsoPart_ >= 0 && torsoPart_ < static_cast<int>(heroMats_.size())
                     ? heroMats_[torsoPart_] : grimRoot * Mat4::translate(restTorso_);
    Vec3 seat = torso.transformPoint(tuning.haraPerch);
    Quat upright = Quat::fromMat4(grimRoot);
    Quat turn = slerp(Quat::fromMat4(torso), upright, clampf(tuning.haraUpright, 0, 1)) *
                Quat::axisAngle(Vec3(0, 1, 0), haraYaw_);
    Vec3 pos = seat;
    Quat rot = turn;
    if (haraHop_ >= 0) {
        // Hopping: an arc above where the seat would be on a standing Grim, so
        // she keeps pace with the roll without being rolled.
        float u = clampf(haraHop_ / std::fmax(0.05f, tuning.rollTime), 0, 1);
        Vec3 hop = grimRoot.transformPoint(restTorso_ + tuning.haraPerch) +
                   Vec3(0, std::sin(u * PI) * tuning.haraHopHeight, 0);
        float w = u < 0.15f ? u / 0.15f : (u > 0.8f ? (1 - u) / 0.2f : 1.0f);
        w = w * w * (3 - 2 * w);
        pos = lerp(seat, hop, w);
        rot = slerp(turn, upright, w);
    }
    float s = tuning.haraSize;
    return Mat4::translate(pos) * rot.toMat4() * Mat4::scale(Vec3(s, s, s));
}

float ReaperScene::scytheGap(const Mat4& haraRoot) const {
    // Hara as three balls on her bones as she is posed: body, neck, head.
    struct Ball { int part; Vec3 at; float r; };
    const Ball parts[] = {{hara_.rig.findPart("hara_body"), Vec3(), 0.09f},
                          {hara_.rig.findPart("hara_neck_3"), Vec3(), 0.05f},
                          {hara_.rig.findPart("hara_head"), Vec3(0, 0.03f, 0.02f), 0.10f}};
    float s = tuning.haraSize, gap = 9;
    for (const Ball& b : parts) {
        Vec3 at = b.part >= 0 && b.part < static_cast<int>(haraLocal_.size()) ? haraLocal_[b.part].transformPoint(b.at) : b.at;
        Vec3 c = haraRoot.transformPoint(at);
        for (const auto& sp : scythePoints_) {
            if (sp.first >= static_cast<int>(heroMats_.size())) continue;
            gap = std::fmin(gap, length(c - heroMats_[sp.first].transformPoint(sp.second)) - b.r * s);
        }
    }
    return gap;
}

int ReaperScene::pickFireTarget() {
    // Aim along the stick if it is held, otherwise the way Grim faces.
    Vec3 aim = length(moveWish_) > 0.3f ? moveWish_ * (1.0f / length(moveWish_))
                                        : Vec3(std::sin(player.facing), 0, std::cos(player.facing));
    haraAimDir_ = aim;
    haraAimAt_ = player.pos + aim * 10.0f + Vec3(0, 0.5f, 0);
    float cone = std::cos(radians(tuning.fireballAimCone));
    int best = -1;
    float bestScore = 1e9f;
    for (size_t i = 0; i < demons.size(); ++i) {
        const Demon& d = demons[i];
        if (!d.alive) continue;
        Vec3 to = d.pos - player.pos;
        float dist = length(to);
        Vec3 flat(to.x, 0, to.z);
        float fl = length(flat);
        if (dist > tuning.fireballRange) continue;
        float c = fl > 0.05f ? dot(flat * (1.0f / fl), aim) : 1.0f;
        if (c < cone) continue;
        float score = dist * (2.0f - c);   // near, and near straight ahead
        if (score < bestScore) { bestScore = score; best = static_cast<int>(i); }
    }
    if (best >= 0) haraAimAt_ = demons[best].pos;
    return best;
}

void ReaperScene::fireFireball() {
    Fireball f;
    f.pos = f.prev = haraMuzzle_;
    f.target = shotTarget_ >= 0 && demons[shotTarget_].alive ? shotTarget_ : -1;
    Vec3 dir = f.target >= 0 ? demons[f.target].pos - f.pos : haraAimDir_;
    float l = length(dir);
    dir = l > 1e-4f ? dir * (1.0f / l) : Vec3(std::sin(player.facing), 0, std::cos(player.facing));
    f.vel = dir * tuning.fireballSpeed;
    f.life = tuning.fireballLife;
    fireballs.push_back(f);

    Burst puff;
    puff.at = f.pos;
    puff.count = 8;
    puff.direction = dir;
    puff.spread = 0.5f;
    puff.speedMin = 1.0f;
    puff.speedMax = 3.0f;
    puff.sizeMin = 0.04f;
    puff.sizeMax = 0.09f;
    puff.lifeMin = 0.1f;
    puff.lifeMax = 0.25f;
    puff.color = {255, 210, 70, 255};
    puff.color2 = {255, 90, 20, 255};
    puff.gravity = -1.0f;
    puff.drag = 4.0f;
    puff.glow = true;
    particles.burst(puff);
}

void ReaperScene::updateHara(float dt, bool fire, bool fireHeld) {
    if (fireCooldown_ > 0) fireCooldown_ -= dt;
    if (haraHop_ >= 0) {
        haraHop_ += dt;
        if (haraHop_ >= tuning.rollTime) {
            haraHop_ = -1;
            haraAnim_.play("perch");
        }
    }
    if (haraBusy_ > 0) {
        haraBusy_ -= dt;
        if (haraBusy_ <= 0 && haraHop_ < 0) haraAnim_.play("perch");
    }
    bool canFire = haraWithGrim && !dead() && haraHop_ < 0;
    if (canFire && (fire || fireHeld) && fireCooldown_ <= 0 && shotDelay_ < 0) {
        fireCooldown_ = tuning.fireballCooldown;
        shotDelay_ = tuning.fireballDelay;
        shotTarget_ = pickFireTarget();
        haraAimTimer_ = 0.9f;
        haraPlayOnce("shoot");
    }

    // She turns her body to face what she is spitting at, then back.
    float want = 0;
    if (haraAimTimer_ > 0) {
        haraAimTimer_ -= dt;
        Vec3 at = shotTarget_ >= 0 && demons[shotTarget_].alive ? demons[shotTarget_].pos : haraAimAt_;
        Vec3 to = at - player.pos;
        if (length(Vec3(to.x, 0, to.z)) > 0.2f)
            want = clampf(wrapAngle(std::atan2(to.x, to.z) - player.facing), -1.4f, 1.4f);
    }
    haraYaw_ += (want - haraYaw_) * (1.0f - std::exp(-14.0f * dt));

    // Pose her where she is this step, so fireballs leave her actual mouth.
    Mat4 grimRoot = Mat4::translate(player.pos - Vec3(0, player.half.y, 0)) * Mat4::rotY(player.facing);
    heroAnim_.matrices(grimRoot, heroMats_);
    if (torsoPart_ >= 0 && torsoPart_ < static_cast<int>(heroMats_.size()))
        grimTorso_ = heroMats_[torsoPart_].transformPoint(Vec3());
    haraRoot_ = haraTransform(grimRoot);
    haraGap_ = scytheGap(haraRoot_);
    float speed = 1.0f;
    if (haraHop_ >= 0) {
        int a = hara_.rig.findAnim("hop");
        if (a >= 0) speed = hara_.rig.anims[a].duration / std::fmax(0.05f, tuning.rollTime);
    }
    haraAnim_.update(dt, speed);
    haraAnim_.matrices(haraRoot_, haraMats_);
    haraAnim_.matrices(Mat4::identity(), haraLocal_);   // her pose on its own, for dodging the scythe
    haraMuzzle_ = muzzlePart_ >= 0 && muzzlePart_ < static_cast<int>(haraMats_.size())
                      ? haraMats_[muzzlePart_].transformPoint(Vec3()) : haraRoot_.transformPoint(Vec3(0, 0, 0.3f));

    if (shotDelay_ >= 0) {
        shotDelay_ -= dt;
        if (shotDelay_ < 0 && canFire) fireFireball();
    }
}

void ReaperScene::updateFireballs(float dt) {
    AttackDef hit;
    hit.damage = std::max(1, static_cast<int>(tuning.fireballDamage + 0.5f));
    auto explode = [&](const Vec3& at, const Vec3& dir) {
        Burst b;
        b.at = at;
        b.count = 18;
        b.direction = dir * -1.0f;
        b.spread = 0.9f;
        b.speedMin = 1.5f;
        b.speedMax = 5.0f;
        b.sizeMin = 0.05f;
        b.sizeMax = 0.14f;
        b.lifeMin = 0.15f;
        b.lifeMax = 0.4f;
        b.color = {255, 220, 90, 255};
        b.color2 = {240, 70, 15, 255};
        b.gravity = -0.5f;
        b.drag = 3.0f;
        b.glow = true;
        particles.burst(b);
    };
    for (Fireball& f : fireballs) {
        f.life -= dt;
        if (f.life <= 0) { explode(f.pos, Vec3()); continue; }
        float sp = length(f.vel);
        Vec3 dir = sp > 1e-4f ? f.vel * (1.0f / sp) : Vec3(0, 0, 1);
        // Steer towards its demon (a little help hitting things that fly).
        if (f.target >= 0 && demons[f.target].alive) {
            Vec3 want = demons[f.target].pos - f.pos;
            float wl = length(want);
            if (wl > 1e-3f) {
                want = want * (1.0f / wl);
                dir = dir + (want - dir) * std::fmin(1.0f, tuning.fireballHoming * dt);
                float dl = length(dir);
                dir = dl > 1e-4f ? dir * (1.0f / dl) : want;
            }
        }
        f.vel = dir * tuning.fireballSpeed;
        Vec3 p = f.pos;
        MoveResult mr = world.moveBox(p, Vec3(0.08f, 0.08f, 0.08f), f.vel * dt);
        f.pos = p;
        if (mr.hitGround || mr.hitCeiling || mr.hitWall) { explode(f.pos, dir); f.life = 0; continue; }
        for (Demon& d : demons) {
            if (!d.alive) continue;
            if (length(d.pos - f.pos) < tuning.fireballRadius + 0.55f * demonTypes[d.type].size) {
                hitDemon(d, hit, dir);
                explode(f.pos, dir);
                f.life = 0;
                break;
            }
        }
        if (f.life <= 0) continue;
        Burst trail;
        trail.at = f.pos;
        trail.count = 2;
        trail.direction = dir * -1.0f;
        trail.spread = 0.35f;
        trail.speedMin = 0.5f;
        trail.speedMax = 1.5f;
        trail.sizeMin = 0.05f;
        trail.sizeMax = 0.11f;
        trail.lifeMin = 0.12f;
        trail.lifeMax = 0.28f;
        trail.color = {255, 200, 60, 255};
        trail.color2 = {230, 60, 15, 255};
        trail.gravity = -1.5f;
        trail.drag = 2.0f;
        trail.glow = true;
        particles.burst(trail);
    }
    fireballs.erase(std::remove_if(fireballs.begin(), fireballs.end(), [](const Fireball& f) { return f.life <= 0; }),
                    fireballs.end());
}
