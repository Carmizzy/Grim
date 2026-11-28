// The enemies: how each kind moves and attacks (touch, swoop, ranged), how
// packs share the work, and the shots ranged kinds fire.
#include "reaper_scene.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace eng;

Mat4 ReaperScene::demonRoot(const Demon& d, const Vec3& pos, float facing) const {
    const DemonType& t = demonTypes[d.type];
    Vec3 at = t.ground ? pos - Vec3(0, t.middle * t.size, 0) : pos;
    return Mat4::translate(at) * Mat4::rotY(facing) * Mat4::scale(Vec3(t.size, t.size, t.size));
}

void ReaperScene::demonPlay(Demon& d, const char* anim, bool restart) {
    if (typeModels_[d.type]->rig.findAnim(anim) >= 0) d.anim.play(anim, restart);
}

void ReaperScene::demonGait(Demon& d, const DemonType& type, float moved, float dt, bool stalking) {
    float rate = moved / std::fmax(dt, 1e-4f);
    bool running = rate > 0.6f;
    bool slinking = running && stalking && typeModels_[d.type]->rig.findAnim("sneak") >= 0;
    demonPlay(d, slinking ? "sneak" : running ? "run" : "idle");
    d.animSpeed = running ? clampf(rate / std::fmax(0.5f, type.speed), 0.6f, 1.5f) : 1.0f;
}

namespace {
// A model's socket: "name" itself, or with the model's prefix ("bat_bite",
// "hound_bite", "gob_bite").
int socketPart(const Rig& rig, const std::string& name) {
    int part = rig.findPart(name);
    if (part >= 0) return part;
    std::string tail = "_" + name;
    for (size_t i = 0; i < rig.parts.size(); ++i) {
        const std::string& n = rig.parts[i].name;
        if (n.size() > tail.size() && n.compare(n.size() - tail.size(), tail.size(), tail) == 0)
            return static_cast<int>(i);
    }
    return -1;
}
} // namespace

Vec3 ReaperScene::demonBitePoint(const Demon& d) const {
    const RigModel& m = *typeModels_[d.type];
    int bite = socketPart(m.rig, "bite");
    if (bite < 0) return d.pos;
    std::vector<Mat4> mats;
    d.anim.matrices(demonRoot(d, d.pos, d.facing), mats);
    return mats[bite].transformPoint(Vec3());
}

// A flying biter: hovers off to one side of Grim at head height, rears back
// as a warning, lunges through where he was, then backs off and comes again.
// Only the lunge hurts, and only if its mouth reaches him.
// A kind with keen senses (sense=): notices Grim from further off, and hears
// a fight near it.
bool ReaperScene::senses(const Demon& d, const DemonType& type, float dist) const {
    if (dead()) return false;
    if (type.sense <= 0) return dist < tuning.demonAggroRange;
    if (dist < type.sense) return true;
    for (const Demon& o : demons)
        if (&o != &d && o.alive && o.engaged >= 0 && length(o.pos - d.pos) < 12.0f) return dist < type.sense * 1.5f;
    return false;
}

// Where a behind=1 kind wants to be: at Grim's back, the ones after the first
// spread across it.
float ReaperScene::behindAngle(const Demon& d) const {
    static const float spread[] = {0, 0.6f, -0.6f, 1.1f, -1.1f};
    int k = 0;
    for (const Demon& o : demons)
        if (&o != &d && o.alive && o.engaged >= 0 && demonTypes[o.type].behind && o.engaged < d.engaged) ++k;
    return player.facing + PI + spread[k % 5];
}

void ReaperScene::updateSwoop(Demon& d, const DemonType& type, float dt) {
    Vec3 chest = player.pos + Vec3(0, 0.3f, 0);
    Vec3 to = chest - d.pos;
    float dist = length(to);
    bool awake = !dead() && (senses(d, type, dist) || d.hunt);
    if (awake && d.engaged < 0) d.engaged = ++engageCounter_;
    if (!awake) d.engaged = -1;
    auto faceTowards = [&](const Vec3& v) {
        if (length(Vec3(v.x, 0, v.z)) > 0.05f) d.facing = std::atan2(v.x, v.z);
    };
    if (d.modeTimer > 0) d.modeTimer -= dt;
    switch (d.mode) {
    case Demon::Mode::Chase: {
        if (!type.ground) demonPlay(d, "fly");
        Vec3 flat(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z);
        float fl = length(flat);
        Vec3 goal = d.home;
        float angleOff = 0;   // how far round it still has to go to its spot
        if (awake) {
            // Its place round Grim. The first one in comes at him from where it
            // is; the rest flank him: his left, his right, behind, the back
            // corners, the front corners (measured from where he faces, so
            // they move round as he turns).
            static const float slots[] = {90, -90, 180, 135, -135, 45, -45};
            int rank = attackRank(d);
            float here = fl > 0.05f ? std::atan2(flat.x, flat.z) : player.facing;
            float want = here + 0.1f * d.side;    // the leader drifts slowly round him
            float radius = type.range, lift = 0;
            if (type.behind) {
                // Sneaking round to his back (whoever got to him first).
                want = behindAngle(d);
                rank = std::max(rank, 1);
            } else if (rank > 0) {
                int k = (rank - 1) % 7;
                want = player.facing + radians(slots[k]);
                radius += 0.8f * static_cast<float>((rank - 1) / 7);   // a second ring if there are many
            }
            // Fly round him to the spot rather than through him, swinging
            // wide and a little higher on the way so it passes round the
            // outside of the others.
            angleOff = wrapAngle(want - here);
            if (type.behind && std::fabs(angleOff) > 0.45f) {
                radius += 3.0f;       // wide round, out of his sight
            } else if (rank > 0 && std::fabs(angleOff) > 0.45f) {
                radius += 1.1f;
                lift = 0.4f;
            }
            // Aim a little way further round (its speed sets the pace).
            float next = here + clampf(angleOff, -0.35f, 0.35f);
            goal = player.pos + Vec3(std::sin(next), 0, std::cos(next)) * radius + Vec3(0, type.hover + lift, 0);
            if (rank <= 0) angleOff = 0;
        }
        Vec3 step = goal - d.pos;
        float sl = length(step);
        if (type.ground) step.y = 0, sl = length(step);
        bool stalking = type.behind && awake && std::fabs(angleOff) > 0.45f;   // slinking round to his back
        float speed = type.speed * (stalking ? 0.85f : 1.0f);
        float moved = std::fmin(speed * dt, sl);
        if (sl > 0.05f) d.pos += step * (moved / sl);
        // Gallop while it covers ground (slink while stalking), stand and
        // growl when it is in place.
        if (type.ground) demonGait(d, type, moved, dt, stalking);
        if (awake) faceTowards(to); else if (sl > 0.3f) faceTowards(step);
        // At its distance and height (and, for a flanker, at its spot), and
        // ready: start the warning.
        float flatDist = length(Vec3(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z));
        bool inPlace = std::fabs(flatDist - type.range) < 0.6f + 0.8f * static_cast<float>(std::max(0, attackRank(d) - 1) / 7) &&
                       (type.ground || std::fabs(d.pos.y - (player.pos.y + type.hover)) < 0.5f) && std::fabs(angleOff) < 0.45f;
        // In a group, only max_attackers may be attacking at once.
        int attacking = 0;
        for (const Demon& o : demons)
            if (o.alive && (o.mode == Demon::Mode::Windup || o.mode == Demon::Mode::Lunge)) ++attacking;
        // A bear with Grim right in front of it slashes instead (left, then right).
        bool close = type.slashRange > 0 && flatDist < type.slashRange;
        if (awake && d.cooldown <= 0 && close && !invulnerable() && attacking < tuning.maxAttackers) {
            d.slash = d.slash == 1 ? 2 : 1;
            d.mode = Demon::Mode::Windup;
            d.modeTimer = type.slashWindup;
            demonPlay(d, d.slash == 1 ? "slash_l" : "slash_r", true);   // the raise and the swipe
        } else if (awake && d.cooldown <= 0 && inPlace && !invulnerable() && attacking < tuning.maxAttackers) {
            d.slash = 0;
            d.mode = Demon::Mode::Windup;
            d.modeTimer = type.windup;
            demonPlay(d, "windup", true);
        }
        break;
    }
    case Demon::Mode::Windup:
        // Holds in the air, rising a little, turning to track him; then goes.
        faceTowards(to);
        if (!type.ground) d.pos += Vec3(0, 0.3f, 0) * dt;   // a bat rises a little; a hound crouches
        d.animSpeed = 1.0f;
        if (d.modeTimer <= 0) {
            d.mode = Demon::Mode::Lunge;
            d.modeTimer = d.slash ? type.slashTime : type.lungeTime;
            d.chargeFired = false;
            Vec3 aim = type.ground ? Vec3(to.x, 0, to.z) : to;   // a hound pounces along the ground
            float al = length(aim);
            d.lungeDir = al > 0.01f ? aim * (1.0f / al) : Vec3(std::sin(d.facing), 0, std::cos(d.facing));
            if (!d.slash) demonPlay(d, "lunge", true);   // a slash's animation is already playing
        }
        break;
    case Demon::Mode::Lunge: {
        d.pos += d.lungeDir * ((d.slash ? 1.5f : type.lungeSpeed) * dt);   // a slash steps in; a charge charges
        // The red bear: its fireballs leave its back partway into the charge,
        // one to each side of Grim.
        if (!d.slash && type.chargeShots > 0 && !d.chargeFired && type.lungeTime - d.modeTimer >= type.chargeShotAt) {
            d.chargeFired = true;
            Vec3 side(d.lungeDir.z, 0, -d.lungeDir.x);
            for (int i = 0; i < type.chargeShots; ++i) {
                const char* sock = i % 2 == 0 ? "back_l" : "back_r";
                float sgn = i % 2 == 0 ? 1.0f : -1.0f;   // back_l (its left) aims to its left of Grim
                EnemyShot shot;
                shot.pos = shot.prev = demonSocket(d, sock);
                Vec3 target = chest + side * (sgn * type.chargeShotSpread * (1.0f + static_cast<float>(i / 2)));
                Vec3 dir = target - shot.pos;
                float dl = length(dir);
                shot.vel = (dl > 1e-3f ? dir * (1.0f / dl) : d.lungeDir) * type.shotSpeed;
                shot.life = type.shotLife;
                shot.damage = (type.chargeShotDamage > 0 ? type.chargeShotDamage : type.damage) * d.damageScale;
                shot.radius = type.shotRadius;
                shot.type = d.type;
                enemyShots.push_back(shot);
                Burst puff;
                puff.at = shot.pos;
                puff.count = 10;
                puff.direction = shot.vel * (1.0f / std::fmax(1e-3f, type.shotSpeed));
                puff.spread = 0.5f;
                puff.speedMin = 1.0f;
                puff.speedMax = 3.0f;
                puff.sizeMin = 0.05f;
                puff.sizeMax = 0.12f;
                puff.lifeMin = 0.15f;
                puff.lifeMax = 0.35f;
                puff.color = type.wings;
                puff.color2 = type.eyes;
                puff.glow = true;
                particles.burst(puff);
            }
        }
        // Its mouth (or, slashing, its paw) against Grim's body (a line from
        // his knees to his head). The first part of the swing is still the
        // warning: strike= / slash_strike= seconds in, contact does not hurt,
        // so a demon already on top of him does not connect the instant the
        // held pose ends. The swing itself (the lunge or slash animation) is
        // what he reads.
        Vec3 bite = d.slash ? demonSocket(d, d.slash == 1 ? "claw_l" : "claw_r") : demonBitePoint(d);
        Vec3 a = player.pos - Vec3(0, 0.5f, 0), b = player.pos + Vec3(0, 0.8f, 0);
        float u = clampf(dot(bite - a, b - a) / dot(b - a, b - a), 0, 1);
        bool reached = length(bite - (a + (b - a) * u)) < type.biteRadius * type.size + player.half.x;
        float swing = d.slash ? type.slashTime : type.lungeTime;
        float tell = d.slash ? type.slashStrike : type.strike;
        bool striking = swing - d.modeTimer >= tell;
        // A hit on his back (a sneak attack) is worth sneak= times as much.
        Vec3 fromGrim(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z);
        bool onHisBack = std::sin(player.facing) * fromGrim.x + std::cos(player.facing) * fromGrim.z < -0.3f * length(fromGrim);
        float harm = (d.slash ? type.slashDamage : type.damage) * d.damageScale * (onHisBack ? type.sneak : 1.0f);
        if (striking && reached && !dead() && hurtGrim(harm, d.pos)) {
            d.cooldown = tuning.demonAttackCooldown;
            d.mode = Demon::Mode::Recover;
            d.modeTimer = type.recover;
            demonPlay(d, "fly", true);
        } else if (d.modeTimer <= 0) {
            d.cooldown = tuning.demonAttackCooldown * 0.6f;
            d.mode = Demon::Mode::Recover;
            d.modeTimer = type.recover;
            demonPlay(d, "fly", true);
        }
        break;
    }
    case Demon::Mode::Recover: {
        // Backs off up and away, then circles the other way next time.
        Vec3 away(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z);
        float al = length(away);
        away = al > 0.05f ? away * (1.0f / al) : Vec3(0, 0, 1);
        d.pos += (away * type.speed + Vec3(0, type.ground ? 0.0f : 1.2f, 0)) * dt;
        if (!type.ground && d.pos.y > chest.y + type.hover + 0.8f) d.pos.y = chest.y + type.hover + 0.8f;
        if (type.ground) {
            demonPlay(d, "run");
            d.animSpeed = 0.8f;
        }
        faceTowards(to);
        if (d.modeTimer <= 0) {
            d.mode = Demon::Mode::Chase;
            d.side = -d.side;
        }
        break;
    }
    }
}

int ReaperScene::attackRank(const Demon& d) const {
    if (d.engaged < 0 || !d.alive) return -1;
    int rank = 0;
    for (const Demon& o : demons)
        if (&o != &d && o.alive && o.engaged >= 0 && o.engaged < d.engaged &&
            demonTypes[o.type].ranged == demonTypes[d.type].ranged && demonTypes[o.type].ground == demonTypes[d.type].ground)
            ++rank;
    return rank;
}

Vec3 ReaperScene::demonSocket(const Demon& d, const char* name) const {
    const RigModel& m = *typeModels_[d.type];
    int part = socketPart(m.rig, name);
    if (part < 0) return d.pos;
    std::vector<Mat4> mats;
    d.anim.matrices(demonRoot(d, d.pos, d.facing), mats);
    return mats[part].transformPoint(Vec3());
}

// Ranged enemies. The rules every ranged kind follows:
//  * it hangs back: keep metres from Grim, and always further out than the
//    melee enemies fighting him (so it is behind them), backing off if he
//    closes in;
//  * ranged enemies spread out sideways rather than lining up;
//  * before each shot it warns (its aim animation), then fires straight at
//    where Grim is at that moment, so moving or rolling dodges it;
//  * only max_ranged_attackers aim at once, and each waits shot_cooldown
//    between shots;
//  * a hit from Grim breaks off its aim.
void ReaperScene::updateRanged(Demon& d, const DemonType& type, float dt) {
    Vec3 chest = player.pos + Vec3(0, 0.3f, 0);
    Vec3 to = chest - d.pos;
    float dist = length(to);
    // It sees Grim from further off than the melee kinds, and joins in when
    // an ally near it (its pack) is already fighting him.
    bool awake = !dead() && dist < std::fmax(type.sense > 0 ? type.sense : tuning.demonAggroRange, type.keep + 4.0f);
    if (type.sense > 0 && !awake) awake = senses(d, type, dist);
    if (!dead() && !awake)
        for (const Demon& o : demons)
            if (&o != &d && o.alive && o.engaged >= 0 && length(o.pos - d.pos) < 8.0f) { awake = dist < 20.0f; break; }
    if (d.hunt && !dead()) awake = true;
    if (awake && d.engaged < 0) d.engaged = ++engageCounter_;
    if (!awake) d.engaged = -1;
    if (length(Vec3(to.x, 0, to.z)) > 0.05f) d.facing = std::atan2(to.x, to.z);
    if (d.modeTimer > 0) d.modeTimer -= dt;
    Vec3 flat(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z);
    float flatDist = length(flat);

    switch (d.mode) {
    case Demon::Mode::Chase:
    case Demon::Mode::Lunge: {
        d.mode = Demon::Mode::Chase;
        if (!type.ground) demonPlay(d, "fly");
        bool stalking = false;   // a sneak on its way round to his back
        Vec3 goal = d.home;
        float keep = type.keep;
        if (awake) {
            // Behind the melee enemies fighting Grim: further out than the
            // furthest of them, and round on their side of him.
            float meleeOut = 0;
            Vec3 meleeDir;
            for (const Demon& o : demons) {
                if (!o.alive || o.engaged < 0 || demonTypes[o.type].ranged) continue;
                Vec3 of(o.pos.x - player.pos.x, 0, o.pos.z - player.pos.z);
                meleeOut = std::fmax(meleeOut, length(of));
                meleeDir += of;
            }
            float here = flatDist > 0.05f ? std::atan2(flat.x, flat.z) : player.facing;
            float want = here;
            if (type.behind) {
                // A sneak (the red Soul Cat): round to his back instead, out
                // of his sight on the way, within reach of its breath.
                want = behindAngle(d);
                stalking = std::fabs(wrapAngle(want - here)) > 0.45f;
                if (stalking) keep += 3.0f;
            } else {
                keep = std::fmax(keep, meleeOut + 2.0f);
                if (length(meleeDir) > 0.1f) want = std::atan2(meleeDir.x, meleeDir.z);
                // Spread out: each one after the first takes a place further to one side.
                int rank = attackRank(d);
                if (rank > 0) want += 0.45f * static_cast<float>((rank + 1) / 2) * (rank % 2 ? 1.0f : -1.0f);
            }
            float next = here + clampf(wrapAngle(want - here), -0.35f, 0.35f);
            goal = player.pos + Vec3(std::sin(next), 0, std::cos(next)) * keep + Vec3(0, type.hover, 0);
        }
        Vec3 step = goal - d.pos;
        float sl = length(step);
        // Backs away quicker than it closes in.
        float speed = flatDist < keep * 0.7f ? type.speed * 1.4f : type.speed;
        if (type.ground) step.y = 0, sl = length(step);   // a ground kind keeps its feet down
        float moved = std::fmin(speed * dt, sl);
        if (sl > 0.05f) d.pos += step * (moved / sl);
        // Gallops to its place (slinks while stalking), stands and growls once there.
        if (type.ground) demonGait(d, type, moved, dt, stalking);
        int aiming = 0;
        for (const Demon& o : demons)
            if (o.alive && demonTypes[o.type].ranged && !o.melee && o.mode == Demon::Mode::Windup) ++aiming;
        bool inPlace = std::fabs(flatDist - keep) < 1.5f;
        if (type.behind && inPlace) {   // and at his back
            float here = flatDist > 0.05f ? std::atan2(flat.x, flat.z) : player.facing;
            inPlace = std::fabs(wrapAngle(behindAngle(d) - here)) < 0.5f;
        }
        if (awake && d.cooldown <= 0 && d.shotWait <= 0 && inPlace && aiming < tuning.maxRangedAttackers) {
            d.mode = Demon::Mode::Windup;
            d.modeTimer = type.aim;
            d.spitIn = -1;
            d.animSpeed = 1.0f;
            demonPlay(d, "aim", true);
        }
        break;
    }
    case Demon::Mode::Windup:
        // Holding still to aim: the warning.
        if (d.modeTimer <= 0 && type.breath > 0) {
            // A breath of fire: it pours out for type.breath seconds (see updateDemons).
            d.breathing = type.breath;
            d.shotWait = type.shotCooldown;
            d.mode = Demon::Mode::Recover;
            d.modeTimer = type.breath + 0.3f;
            demonPlay(d, "spit", true);
        } else if (d.modeTimer <= 0 && type.spitAt > 0 && d.spitIn < 0) {
            // The spit begins from the aim pose; the shot leaves at its peak,
            // from wherever its mouth is then (the fireball it has been
            // growing there).
            d.spitIn = type.spitAt;
            demonPlay(d, "spit", true);
        } else if (d.spitIn > 0) {
            d.spitIn = std::fmax(0.0f, d.spitIn - dt);
        }
        if (d.mode == Demon::Mode::Windup && d.modeTimer <= 0 && type.breath <= 0 && (type.spitAt <= 0 || (d.spitIn >= 0 && d.spitIn <= 0.0001f))) {
            EnemyShot shot;
            shot.pos = shot.prev = demonSocket(d, "muzzle");
            Vec3 dir = chest - shot.pos;
            float dl = length(dir);
            shot.vel = (dl > 1e-3f ? dir * (1.0f / dl) : Vec3(std::sin(d.facing), 0, std::cos(d.facing))) * type.shotSpeed;
            shot.life = type.shotLife;
            shot.damage = type.damage * d.damageScale;
            shot.radius = type.shotRadius;
            shot.type = d.type;
            enemyShots.push_back(shot);
            Burst puff;
            puff.at = shot.pos;
            puff.count = 10;
            puff.direction = dir * (1.0f / std::fmax(1e-3f, dl));
            puff.spread = 0.5f;
            puff.speedMin = 1.0f;
            puff.speedMax = 3.0f;
            puff.sizeMin = 0.05f;
            puff.sizeMax = 0.12f;
            puff.lifeMin = 0.1f;
            puff.lifeMax = 0.3f;
            puff.color = {255, 200, 60, 255};
            puff.color2 = {240, 50, 10, 255};
            puff.gravity = -1.0f;
            puff.drag = 4.0f;
            puff.glow = true;
            particles.burst(puff);
            d.shotWait = type.shotCooldown;
            d.cooldown = 0.5f;
            d.mode = Demon::Mode::Recover;
            d.modeTimer = std::fmax(0.1f, 0.4f - type.spitAt);
            if (type.spitAt <= 0) demonPlay(d, "spit", true);
            d.spitIn = -1;
        }
        break;
    case Demon::Mode::Recover:
        if (d.modeTimer <= 0) d.mode = Demon::Mode::Chase;
        break;
    }
}

void ReaperScene::updateEnemyShots(float dt) {
    auto burst = [&](const Vec3& at, int count) {
        Burst b;
        b.at = at;
        b.count = count;
        b.spread = 1.0f;
        b.speedMin = 1.5f;
        b.speedMax = 5.0f;
        b.sizeMin = 0.05f;
        b.sizeMax = 0.15f;
        b.lifeMin = 0.15f;
        b.lifeMax = 0.4f;
        b.color = {255, 210, 80, 255};
        b.color2 = {230, 40, 10, 255};
        b.gravity = -0.5f;
        b.drag = 3.0f;
        b.glow = true;
        particles.burst(b);
    };
    // Grim's scythe cuts a shot out of the air if he swings at it.
    const AttackDef* atk = currentAttack();
    bool cutting = atk && attackProgress() >= atk->hitFrom && attackProgress() <= atk->hitTo;
    Vec3 facing(std::sin(player.facing), 0, std::cos(player.facing));
    for (EnemyShot& s : enemyShots) {
        s.life -= dt;
        if (s.life <= 0) { burst(s.pos, 8); continue; }
        Vec3 p = s.pos;
        MoveResult mr = world.moveBox(p, Vec3(0.08f, 0.08f, 0.08f), s.vel * dt);
        s.pos = p;
        if (mr.hitGround || mr.hitCeiling || mr.hitWall) { burst(s.pos, 14); s.life = 0; continue; }
        if (cutting) {
            Vec3 o = s.pos - player.pos;
            Vec3 of(o.x, 0, o.z);
            float ol = length(of);
            if (length(o) < atk->reach && (ol < 1.2f || dot(of, facing) / ol >= std::cos(radians(std::fmin(180.0f, atk->arc))))) {
                burst(s.pos, 18);
                s.life = 0;
                continue;
            }
        }
        // Against Grim's body (knees to head). While he cannot be hurt
        // (rolling, just hit) it flies on through him.
        Vec3 a = player.pos - Vec3(0, 0.5f, 0), b = player.pos + Vec3(0, 0.8f, 0);
        float u = clampf(dot(s.pos - a, b - a) / dot(b - a, b - a), 0, 1);
        if (!dead() && length(s.pos - (a + (b - a) * u)) < s.radius + player.half.x) {
            if (hurtGrim(s.damage, s.pos - s.vel * 0.1f)) {
                burst(s.pos, 20);
                s.life = 0;
                continue;
            }
        }
        Burst trail;
        trail.at = s.pos;
        trail.count = 2;
        trail.direction = s.vel * -1.0f;
        trail.spread = 0.3f;
        trail.speedMin = 0.5f;
        trail.speedMax = 1.5f;
        trail.sizeMin = 0.05f;
        trail.sizeMax = 0.12f;
        trail.lifeMin = 0.12f;
        trail.lifeMax = 0.3f;
        trail.color = {255, 180, 50, 255};
        trail.color2 = {230, 40, 10, 255};
        trail.gravity = -1.5f;
        trail.drag = 2.0f;
        trail.glow = true;
        particles.burst(trail);
    }
    enemyShots.erase(std::remove_if(enemyShots.begin(), enemyShots.end(), [](const EnemyShot& s) { return s.life <= 0; }),
                     enemyShots.end());
}

void ReaperScene::updateDemons(float dt) {
    for (Demon& d : demons) {
        if (!d.alive) continue;
        const DemonType& type = demonTypes[d.type];
        d.anim.update(dt, d.animSpeed);
        if (d.cooldown > 0) d.cooldown -= dt;
        if (d.shotWait > 0) d.shotWait -= dt;
        if (d.flash > 0) d.flash -= dt;
        if (d.barTimer > 0) d.barTimer -= dt;
        Vec3 toPlayer = player.pos - d.pos;
        float dist = length(toPlayer);

        Vec3 before = d.pos;
        // A ground kind: whatever moved it, walls stop it and it stays on the
        // ground (with a hop while it pounces).
        auto keepOnGround = [&]() {
            if (!type.ground) return;
            Vec3 delta = d.pos - before;
            d.pos = before;
            Vec3 half = Vec3(0.3f, 0.25f, 0.3f) * type.size;
            world.moveBox(d.pos, half, Vec3(delta.x, 0, delta.z));
            float gy = 0;
            if (world.groundBelow(d.pos + Vec3(0, 1.0f, 0), half, gy)) {
                float hop = d.mode == Demon::Mode::Lunge && type.lungeTime > 0
                                ? type.hop * std::sin(PI * clampf(1.0f - d.modeTimer / type.lungeTime, 0, 1)) : 0.0f;
                d.pos.y = gy + type.middle * type.size + hop;
            }
        };
        // A hunting (horde) enemy far from Grim closes the distance quicker,
        // so a round does not start with a long wait; near him it fights at
        // its own pace.
        auto rush = [&]() {
            if (!d.hunt || dead() || d.mode != Demon::Mode::Chase) return;
            Vec3 flat(player.pos.x - d.pos.x, 0, player.pos.z - d.pos.z);
            float fl = length(flat);
            if (fl > tuning.huntRushRange) d.pos += flat * (std::fmin(type.speed * tuning.huntRush * dt, fl - tuning.huntRushRange) / fl);
        };
        if (d.stun > 0) {
            d.stun -= dt;
            d.pos += d.push * dt;
            d.breathing = 0;   // a hit stops its breath
            // A plain touch's warning does not finish after a flinch. Swoop
            // and ranged kinds are sent to Recover by the hit itself.
            if (!type.swoop && !type.ranged && d.mode == Demon::Mode::Windup) {
                d.mode = Demon::Mode::Chase;
                d.modeTimer = 0;
            }
            keepOnGround();
            continue;
        }
        // Breathing fire: Grim burns if he is in the cone of flame in front
        // of its mouth (it holds its aim, so he can step out of it).
        if (d.breathing > 0) {
            d.breathing -= dt;
            Vec3 mouth = demonSocket(d, "muzzle");
            Vec3 at = player.pos + Vec3(0, 0.3f, 0) - mouth;
            Vec3 ahead(std::sin(d.facing), 0, std::cos(d.facing));
            float along = at.x * ahead.x + at.z * ahead.z;
            float across = std::sqrt(std::fmax(0.0f, at.x * at.x + at.z * at.z - along * along));
            float reach = type.breathRange * std::fmin(1.0f, (type.breath - d.breathing) / 0.15f);   // it takes a moment to reach full length
            if (!dead() && along > 0 && along < reach + 0.4f && across < along * std::tan(radians(type.breathCone)) + 0.5f &&
                std::fabs(at.y) < 1.4f)
                hurtGrim(type.damage * d.damageScale, d.pos);
        }
        if (type.swoop || type.ranged) {
            // A ranged kind with melee_range bites when Grim comes close, and
            // goes back to shooting when he is well clear (only between attacks).
            if (type.ranged && type.meleeRange > 0 && d.mode == Demon::Mode::Chase && !dead()) {
                float fd = length(Vec3(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z));
                if (!d.melee && fd < type.meleeRange) d.melee = true;
                else if (d.melee && fd > type.meleeRange + 3.0f) d.melee = false;
            }
            if (type.ranged && !d.melee) updateRanged(d, type, dt);
            else updateSwoop(d, type, dt);
            // Keep apart from the others in a pack, except when lunging.
            if (d.mode != Demon::Mode::Lunge) {
                for (const Demon& o : demons) {
                    if (&o == &d || !o.alive || !(demonTypes[o.type].swoop || demonTypes[o.type].ranged)) continue;
                    if (demonTypes[o.type].ground != type.ground) continue;   // hounds run under bats
                    Vec3 off = d.pos - o.pos;
                    float dl = length(off);
                    float want = tuning.demonSpacing * 0.5f * (type.size + demonTypes[o.type].size);
                    if (dl < want && dl > 1e-4f) d.pos += off * ((want - dl) / dl * std::fmin(1.0f, 15.0f * dt));
                    else if (dl <= 1e-4f) d.pos.x += 0.01f;
                }
            }
            rush();
            keepOnGround();
            continue;
        }
        rush();
        // A kind with no attack= still warns before it touches. It holds
        // still (its windup pose, when it has one) for touch_windup, and the
        // touch lands only at the end, and only if it is still on him. Grim
        // walking out, or a hit that staggers or kills it, means no touch.
        if (d.mode == Demon::Mode::Windup) {
            if (d.modeTimer > 0) d.modeTimer -= dt;
            d.animSpeed = 1.0f;
            demonPlay(d, "windup", false);
            if (length(Vec3(toPlayer.x, 0, toPlayer.z)) > 0.05f)
                d.facing = std::atan2(toPlayer.x, toPlayer.z);
            if (d.modeTimer <= 0) {
                d.mode = Demon::Mode::Chase;
                bool onHim = !dead() && dist < tuning.demonTouchRadius * type.size && d.cooldown <= 0;
                if (onHim && hurtGrim(type.damage * d.damageScale, d.pos)) {
                    d.cooldown = tuning.demonAttackCooldown;
                    Vec3 flat(toPlayer.x, 0, toPlayer.z);
                    float fl = length(flat);
                    d.push = (fl > 0.01f ? flat * (1.0f / fl) : Vec3(0, 0, 1)) * -3.0f;
                    d.stun = 0.8f;
                }
            }
            continue;
        }
        if (!dead() && dist < tuning.demonTouchRadius * type.size && d.cooldown <= 0) {
            d.mode = Demon::Mode::Windup;
            d.modeTimer = tuning.touchWindup;
            d.animSpeed = 1.0f;
            demonPlay(d, "windup", true);
            continue;
        }
        bool chase = !dead() && (dist < tuning.demonAggroRange || d.hunt);
        Vec3 goal = chase ? player.pos : d.home;
        Vec3 to = goal - d.pos;
        float len = length(to);
        // Hover just short of Grim while he cannot be hurt, rather than sitting in him.
        float stop = chase && invulnerable() ? tuning.demonTouchRadius * type.size * 0.9f : 0.05f;
        if (len > stop) {
            d.pos += to * (std::fmin(type.speed * dt, len - stop) / len);
            if (len > 0.3f) d.facing = std::atan2(to.x, to.z);
        }
    }
}
