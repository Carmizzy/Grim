// Runs the Grim game scene with scripted input and saves frames as images,
// using the software renderer: a way to see effects (hits, rolls, health bars)
// without a window. Text is not drawn.
//
//   scene_preview <assets/platformer folder> <scenario> <output prefix>
//
// Scenarios: hurt, roll, kinds, hit, perch, fire, swing, bat, pack, ranged, platform
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include "../engine/core/engine.h"
#include "../games/platformer/reaper_scene.h"
#include "soft_renderer.h"

using namespace preview;

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: scene_preview <assets/platformer> <hurt|roll|kinds|hit|platform> <out prefix>\n");
        return 2;
    }
    std::string scenario = argv[2], prefix = argv[3];
    Engine e;
    auto owned = std::make_unique<ReaperScene>(argv[1], std::getenv("SCENE_LEVEL") ? std::getenv("SCENE_LEVEL") : "");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    for (auto& d : g->demons) d.alive = false;
    for (int i = 0; i < 40; ++i) e.frame(frame, in);
    g->camera.pitch = 0.32f;
    g->camera.distance = 7.5f;

    int shots = 0;
    int sw = std::getenv("SCENE_W") ? std::atoi(std::getenv("SCENE_W")) : 640;
    int sh = std::getenv("SCENE_H") ? std::atoi(std::getenv("SCENE_H")) : 400;
    SoftRenderer r(sw, sh);
    if (std::getenv("FULL_DETAIL")) g->lodPixels = 0;
    auto shot = [&]() {
        r.clearFrame();
        e.draw(r);
        char name[512];
        std::snprintf(name, sizeof name, "%s%03d.ppm", prefix.c_str(), shots++);
        r.writePPM(name);
    };
    auto demonAt = [&](int index, const Vec3& pos) -> ReaperScene::Demon& {
        auto& d = g->demons[index];
        d.alive = true;
        d.hp = d.maxHp;
        d.stun = 0;
        d.cooldown = 0;
        d.engaged = -1;
        d.home = d.pos = d.prevPos = pos;
        return d;
    };

    // The Cell starts empty (its enemies come from the altar), and level1 has
    // only some kinds: make sure the level has at least `count` of a kind, by
    // turning spare ones (of other kinds) into it.
    auto ensureKind = [&](const char* name, int count) {
        int type = g->demonTypeIndex(name);
        if (type < 0) return;
        int have = 0;
        for (const auto& d : g->demons) if (d.type == type) ++have;
        std::vector<int> spare;
        for (size_t k = 0; k < g->demons.size(); ++k) {
            const auto& t = g->demonTypes[static_cast<size_t>(g->demons[k].type)];
            if (g->demons[k].type != type && t.name == "soul_bat") spare.push_back(static_cast<int>(k));
        }
        for (size_t k = 0; k < g->demons.size(); ++k)
            if (g->demons[k].type != type && g->demonTypes[static_cast<size_t>(g->demons[k].type)].name != "soul_bat")
                spare.push_back(static_cast<int>(k));
        for (int k : spare) {
            if (have >= count) break;
            auto& d = g->demons[static_cast<size_t>(k)];
            const auto& t = g->demonTypes[static_cast<size_t>(type)];
            d.type = type;
            d.anim.setRig(&g->typeModel(type).rig);
            d.anim.play(t.ground ? "idle" : "fly");
            d.maxHp = d.hp = t.health;
            ++have;
        }
    };
    if (g->demons.empty() && scenario != "horde" && scenario != "platform") {
        std::fprintf(stderr, "this level has no enemies to preview (The Cell starts empty): use SCENE_LEVEL=level1.txt\n");
        return 2;
    }

    if (scenario == "hurt") {
        // A demon flies into Grim: splash, flash, health bar drop.
        g->camera.yaw = 0.6f;
        g->camera.distance = 5.5f;
        auto& d = demonAt(2, g->player.pos + Vec3(0, 0.3f, -2.4f));
        (void)d;
        for (int i = 0; i < 90; ++i) { e.frame(frame, in); shot(); }
    } else if (scenario == "roll") {
        g->camera.yaw = 1.4f;
        g->camera.distance = 5.0f;
        g->camera.pitch = 0.15f;
        for (int i = 0; i < 5; ++i) { e.frame(frame, in); shot(); }
        in.dodgePressed = true;
        for (int i = 0; i < 40; ++i) { e.frame(frame, in); shot(); }
    } else if (scenario == "kinds") {
        // One of each kind of demon in a row in front of Grim.
        g->camera.yaw = 0.0f;
        g->camera.pitch = 0.15f;
        g->camera.distance = 9.0f;
        g->godMode = true;
        g->tuning.demonAggroRange = 0;  // hold still for the picture
        int idx[4] = {0, 2, 4, 11};
        for (int k = 0; k < 4; ++k) {
            auto& d = demonAt(idx[k], g->player.pos + Vec3(-4.5f + 3.0f * k, 0.6f, -4.0f));
            d.type = k;
            d.anim.setRig(nullptr);
        }
        // Rebuild the scene's animators for the changed types.
        g->reloadKeepingDemons();
        for (int i = 0; i < 20; ++i) e.frame(frame, in);
        shot();
    } else if (scenario == "hit") {
        // A heavy attack landing on a demon: sparks, numbers, its health bar.
        g->godMode = true;
        g->camera.yaw = 0.7f;
        auto& d = demonAt(2, g->player.pos + Vec3(0, 0.3f, -2.0f));
        g->player.facing = PI;
        g->tuning.demonAggroRange = 0;
        (void)d;
        in.heavyPressed = true;
        for (int i = 0; i < 45; ++i) { e.frame(frame, in); shot(); }
    } else if (scenario == "perch") {
        // Hara on Grim's shoulder from four sides, close up.
        g->camera.distance = argc > 4 ? std::atof(argv[4]) : 2.4f;
        g->camera.pitch = 0.12f;
        const float views[4][2] = {{0.5f, 0.12f}, {1.5f, 0.12f}, {2.8f, 0.12f}, {1.1f, 0.45f}};
        for (const auto& v : views) {
            g->camera.yaw = v[0];
            g->camera.pitch = v[1];
            for (int i = 0; i < 30; ++i) e.frame(frame, in);
            shot();
        }
    } else if (scenario == "fire") {
        // Hara spits fireballs at a Soul Bat, then at a red one.
        g->godMode = true;
        g->tuning.demonAggroRange = 0;
        g->camera.yaw = 2.2f;
        g->camera.distance = 6.0f;
        g->camera.pitch = 0.2f;
        Vec3 ahead(std::sin(g->player.facing), 0, std::cos(g->player.facing));
        demonAt(0, g->player.pos + ahead * 7.0f + Vec3(0, 0.6f, 0));
        demonAt(2, g->player.pos + ahead * 9.0f + Vec3(1.5f, 0.8f, 0));
        in.fireHeld = true;
        for (int i = 0; i < 80; ++i) { e.frame(frame, in); shot(); }
    } else if (scenario == "swing") {
        // Combos with Hara aboard: does the scythe pass through her?
        g->godMode = true;
        g->camera.yaw = 0.9f;
        g->camera.distance = 3.6f;
        g->camera.pitch = 0.15f;
        const char* keys = argc > 4 ? argv[4] : "lll";
        for (const char* k = keys; *k; ++k) {
            (*k == 'h' ? in.heavyPressed : in.attackPressed) = true;
            for (int i = 0; i < 22; ++i) { e.frame(frame, in); shot(); in.heavyPressed = in.attackPressed = false; }
        }
    } else if (scenario == "bat") {
        // A Soul Bat circles, rears back, lunges and bites; then Grim kills
        // it with two light hits.
        g->camera.yaw = 0.9f;
        g->camera.distance = 6.0f;
        g->camera.pitch = 0.2f;
        auto& d = demonAt(0, g->player.pos + Vec3(2.5f, 0.8f, -2.5f));
        for (int i = 0; i < 150; ++i) { e.frame(frame, in); if (i % 2 == 0) shot(); }
        g->godMode = true;
        g->player.facing = std::atan2(d.pos.x - g->player.pos.x, d.pos.z - g->player.pos.z);
        for (int k = 0; k < 2; ++k) {
            d.stun = 10;
            d.push = Vec3();
            d.pos = g->player.pos + Vec3(std::sin(g->player.facing), 0, std::cos(g->player.facing)) * 1.8f + Vec3(0, 0.4f, 0);
            in.attackPressed = true;
            for (int i = 0; i < 22; ++i) { e.frame(frame, in); in.attackPressed = false; shot(); }
        }
        for (int i = 0; i < 30; ++i) { e.frame(frame, in); shot(); }
    } else if (scenario == "pack") {
        // Five Soul Bats from in front: the first comes straight in, the
        // rest fly round to flank Grim. Seen from above and behind him.
        g->camera.yaw = g->player.facing + PI;
        g->camera.distance = 9.0f;
        g->camera.pitch = 0.85f;
        g->health = g->maxHealth = 100000;
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f)), side(ahead.z, 0, -ahead.x);
        int n = 0;
        for (size_t k = 0; k < g->demons.size() && n < 5; ++k) {
            if (!g->demonTypes[g->demons[k].type].swoop) continue;
            demonAt(static_cast<int>(k), g->player.pos + ahead * (n == 0 ? 6.0f : 8.5f) + side * (n - 2.0f) + Vec3(0, 0.8f, 0));
            ++n;
        }
        for (int i = 0; i < 300; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            if (i % 2 == 0) shot();
        }
    } else if (scenario == "look") {
        // Stills of the level: Grim at x z (default: where he starts), the
        // camera at yaw and pitch (degrees, default behind him), distance d.
        //   scene_preview <assets> look <prefix> [x z yaw pitch d]
        // (SCENE_ENEMIES=1 keeps the enemies, still, where they stand.)
        bool keep = std::getenv("SCENE_ENEMIES") != nullptr;
        if (!keep) for (auto& d : g->demons) d.alive = false;
        else {
            g->tuning.demonAggroRange = 0;
            for (auto& d : g->demons) d.alive = true, d.pos = d.prevPos = d.home;
        }
        if (argc > 5) g->player.teleport(Vec3(static_cast<float>(std::atof(argv[4])), 1.0f, static_cast<float>(std::atof(argv[5]))));
        if (argc > 6) g->camera.yaw = radians(static_cast<float>(std::atof(argv[6])));
        if (argc > 7) g->camera.pitch = radians(static_cast<float>(std::atof(argv[7])));
        if (argc > 8) g->camera.distance = static_cast<float>(std::atof(argv[8]));
        for (int i = 0; i < 60; ++i) e.frame(frame, in);
        shot();
    } else if (scenario == "cats") {
        // A Soul Cat and a red one, in front of Grim, sneaking round to his
        // back: the cat pounces, the red one breathes fire. From above.
        g->camera.yaw = g->player.facing + PI;
        g->camera.distance = 11.0f;
        g->camera.pitch = 0.9f;
        g->health = g->maxHealth = 100000;
        ensureKind("soul_cat", 1);
        ensureKind("soul_cat_red", 1);
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f)), side(ahead.z, 0, -ahead.x);
        int n = 0;
        for (size_t k = 0; k < g->demons.size() && n < 2; ++k) {
            const auto& t = g->demonTypes[g->demons[k].type];
            if (!t.behind || (n == 0 && t.ranged) || (n == 1 && !t.ranged)) continue;
            demonAt(static_cast<int>(k), g->player.pos + ahead * 7.0f + side * (n ? 2.0f : -2.0f));
            ++n;
        }
        int frames = 360;
        if (const char* v = std::getenv("SCENE_FRAMES")) frames = std::atoi(v);
        for (int i = 0; i < frames; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            if (i % 6 == 0) shot();
        }
    } else if (scenario == "bears") {
        // A red Soul Bear in front of Grim: it circles, rears, charges, and
        // its two back fireballs fan out to his sides. From above and behind.
        g->camera.yaw = g->player.facing + PI;
        g->camera.distance = 11.0f;
        g->camera.pitch = 0.8f;
        g->health = g->maxHealth = 100000;
        ensureKind("soul_bear_red", 1);
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f));
        for (size_t k = 0; k < g->demons.size(); ++k)
            if (g->demonTypes[g->demons[k].type].chargeShots > 0) {
                demonAt(static_cast<int>(k), g->player.pos + ahead * 7.0f);
                break;
            }
        int frames = 300;
        if (const char* v = std::getenv("SCENE_FRAMES")) frames = std::atoi(v);
        for (int i = 0; i < frames; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            if (i % 3 == 0) shot();
        }
    } else if (scenario == "horde") {
        // At the altar, start the horde and watch round 1 (and later rounds
        // with SCENE_ROUND=n) come in. Seen from behind and above Grim.
        g->player.teleport(Vec3(0, 1, 2.5f));
        g->player.facing = 0;
        g->camera.yaw = 0;
        g->camera.distance = 14.0f;
        g->camera.pitch = 0.75f;
        g->godMode = true;
        for (int i = 0; i < 30; ++i) e.frame(frame, in);
        shot();
        in.interactPressed = true;
        e.frame(frame, in);
        in.interactPressed = false;
        if (const char* v = std::getenv("SCENE_ROUND")) g->hordeRules.firstBreak = 0.2f, g->hordeRules.healthUp = 0, (void)v;
        int frames = 420;
        if (const char* v = std::getenv("SCENE_FRAMES")) frames = std::atoi(v);
        for (int i = 0; i < frames; ++i) {
            g->player.teleport(g->player.pos);
            e.frame(frame, in);
            if (i % 20 == 0) shot();
        }
    } else if (scenario == "hounds") {
        // Three Soul Hounds and three Soul Bats from in front: the hounds run
        // in under the bats, flank Grim on the ground and pounce. Seen from
        // low and behind him.
        g->camera.yaw = g->player.facing + PI;
        g->camera.distance = 8.0f;
        g->camera.pitch = 0.45f;
        g->health = g->maxHealth = 100000;
        ensureKind("soul_hound", 3);
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f)), side(ahead.z, 0, -ahead.x);
        int hounds = 0, bats = 0;
        for (size_t k = 0; k < g->demons.size(); ++k) {
            const auto& t = g->demonTypes[g->demons[k].type];
            if (t.ground && hounds < 3) {
                demonAt(static_cast<int>(k), g->player.pos + ahead * (hounds == 0 ? 6.0f : 7.5f) + side * (hounds - 1.0f) * 2.0f);
                ++hounds;
            } else if (t.swoop && !t.ground && !t.ranged && bats < 3) {
                demonAt(static_cast<int>(k), g->player.pos + ahead * 7.0f + side * (bats - 1.0f) * 1.2f + Vec3(0, 0.8f, 0));
                ++bats;
            }
        }
        int frames = 150;
        if (const char* v = std::getenv("SCENE_FRAMES")) frames = std::atoi(v);
        for (int i = 0; i < frames; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            if (i % 2 == 0) shot();
        }
    } else if (scenario == "ranged") {
        // Four Soul Bats close in and flank while two red ones hang back
        // behind them and spit fireballs. Seen from above and behind Grim.
        g->camera.yaw = g->player.facing + PI;
        g->camera.distance = 17.0f;
        g->camera.pitch = 1.25f;
        g->health = g->maxHealth = 100000;
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f)), side(ahead.z, 0, -ahead.x);
        int melee = 0, red = 0;
        for (size_t k = 0; k < g->demons.size(); ++k) {
            const auto& t = g->demonTypes[g->demons[k].type];
            if (t.swoop && melee < 4) {
                demonAt(static_cast<int>(k), g->player.pos + ahead * (melee == 0 ? 6.0f : 8.0f) + side * (melee - 1.5f) + Vec3(0, 0.8f, 0));
                ++melee;
            } else if (t.ranged && red < 2) {
                demonAt(static_cast<int>(k), g->player.pos + ahead * 11.0f + side * (red * 3.0f - 1.5f) + Vec3(0, 1.4f, 0));
                ++red;
            }
        }
        for (int i = 0; i < 360; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            if (i % 2 == 0) shot();
        }
    } else if (scenario == "redbat") {
        // A red Soul Bat seen side on: its fireball swells in its mouth as it
        // aims, it thrusts and lets go; then Grim comes close and it bites.
        g->health = g->maxHealth = 100000;
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f)), side(ahead.z, 0, -ahead.x);
        int k = g->demonTypeIndex("soul_bat_red");
        int idx = -1;
        for (size_t j = 0; j < g->demons.size(); ++j) if (g->demons[j].type == k) { idx = static_cast<int>(j); break; }
        if (idx < 0) { std::fprintf(stderr, "no red bat in this level\n"); return 2; }
        auto& d = demonAt(idx, g->player.pos + ahead * 8.0f + Vec3(0, 1.4f, 0));
        g->camera.distance = 10.0f;
        g->camera.pitch = 0.15f;
        auto frameUp = [&]() { g->camera.yaw = f + PI * 0.62f; };   // side on, a little behind Grim
        for (int i = 0; i < 220; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            frameUp();
            if (i % 2 == 0) shot();
        }
        d.mode = ReaperScene::Demon::Mode::Chase;
        d.pos = g->player.pos + ahead * 2.5f + Vec3(0, 1.4f, 0) + side * 0.01f;
        for (int i = 0; i < 160; ++i) {
            g->player.teleport(g->player.pos);
            g->player.facing = f;
            e.frame(frame, in);
            frameUp();
            if (i % 2 == 0) shot();
        }
    } else if (scenario == "platform") {
        // The graveyard's moving slab, with Grim standing on it. Demons are
        // already switched off above. A handful of frames as it rises.
        if (g->world.platforms.empty()) {
            std::fprintf(stderr, "this level has no moving platform (the demo is in level1.txt: SCENE_LEVEL=level1.txt)\n");
            return 2;
        }
        const eng::MovingPlatform& p = g->world.platforms[0];
        g->player.teleport(p.center + Vec3(0, p.half.y + g->player.half.y + 0.05f, 0));
        // Low and to the side, so the rise reads against the grass and the
        // tombstones instead of the camera climbing with him.
        g->camera.yaw = 1.35f;
        g->camera.pitch = 0.12f;
        g->camera.distance = 16.0f;
        for (int i = 0; i < 180; ++i) {
            e.frame(frame, in);
            if (i % 30 == 0) shot();
        }
    } else {
        std::fprintf(stderr, "unknown scenario %s\n", scenario.c_str());
        return 2;
    }
    std::printf("%d frames\n", shots);
    return 0;
}
