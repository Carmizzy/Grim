// Automated tests for the engine core and the game logic. No window needed.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <memory>
#include <string>
#include "../engine/core/character.h"
#include "../engine/core/collision.h"
#include "../engine/core/datafile.h"
#include "../engine/core/engine.h"
#include "../engine/core/orbit_camera.h"
#include "../engine/core/partanim.h"
#include "../engine/core/mesh.h"
#include "../engine/core/rig_model.h"
#include "../games/platformer/reaper_scene.h"

using namespace eng;

static int g_failed = 0, g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failed; \
    std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
static bool approx(float a, float b, float tol = 1e-3f) { return std::fabs(a - b) <= tol; }

static void testMath() {
    Vec3 p = Mat4::rotY(PI / 2).transformPoint({0, 0, 1});
    CHECK(approx(p.x, 1) && approx(p.z, 0));               // facing 90 degrees points +x
    p = Mat4::rotX(PI / 2).transformPoint({0, 1, 0});
    CHECK(approx(p.z, 1) && approx(p.y, 0));               // positive pitch leans forward
    p = (Mat4::translate({1, 2, 3}) * Mat4::scale({2, 2, 2})).transformPoint({1, 1, 1});
    CHECK(approx(p.x, 3) && approx(p.y, 4) && approx(p.z, 5));
    CHECK(approx(wrapAngle(3 * PI), PI, 1e-3f) || approx(wrapAngle(3 * PI), -PI, 1e-3f));
    OrbitCamera cam;
    CHECK(approx(cam.right().x, 1) && approx(cam.forward().z, -1));
    cam.look(0.5f, 0);                                  // look right
    CHECK(cam.forward().x > 0);
}

static void testQuat() {
    // Quaternions from degrees match the matrix version, for awkward angles too.
    for (Vec3 d : {Vec3(30, 60, -45), Vec3(89, 170, 20), Vec3(-90, 10, 100), Vec3(0, 0, 0)}) {
        Mat4 a = Mat4::euler(d), b = Quat::euler(d).toMat4();
        bool same = true;
        for (int i = 0; i < 16; ++i) same = same && approx(a.m[i], b.m[i], 1e-4f);
        CHECK(same);
    }
    // Two different angle sets for the same rotation blend without wandering.
    Quat q1 = Quat::euler({40, 30, 10}), q2 = Quat::euler({180 - 40, 30 + 180, 10 + 180});
    Vec3 p = slerp(q1, q2, 0.5f).toMat4().transformPoint({0, 0, 1});
    Vec3 e = q1.toMat4().transformPoint({0, 0, 1});
    CHECK(approx(p.x, e.x) && approx(p.y, e.y) && approx(p.z, e.z));
    // Halfway between 0 and 90 degrees is 45.
    Vec3 h = slerp(Quat::euler({0, 0, 0}), Quat::euler({0, 90, 0}), 0.5f).toMat4().transformPoint({0, 0, 1});
    CHECK(approx(h.x, std::sin(PI / 4)) && approx(h.z, std::cos(PI / 4)));
}

static void testDataFile() {
    DataFile f = DataFile::fromString("# comment\nbox 1 2.5 -3  # trailing\n\n  name hello\n");
    CHECK(f.lines.size() == 2);
    CHECK(f.lines[0].key() == "box" && approx(f.lines[0].num(2), 2.5f) && approx(f.lines[0].num(3), -3));
    CHECK(approx(f.lines[0].num(9, 7), 7));
    CHECK(f.lines[1].str(1) == "hello" && f.lines[1].lineNumber == 4);
}

static CollisionWorld flatWorld() {
    CollisionWorld w;
    w.boxes.push_back({{0, -0.5f, 0}, {50, 0.5f, 50}}); // ground, top at y=0
    return w;
}

static void testCollision() {
    CollisionWorld w = flatWorld();
    w.boxes.push_back({{5, 1, 0}, {1, 1, 1}});           // wall from x=4..6
    Vec3 half{0.4f, 0.9f, 0.4f};
    Vec3 pos{0, 5, 0};
    MoveResult r = w.moveBox(pos, half, {0, -10, 0});
    CHECK(r.hitGround && approx(pos.y, 0.9f));
    r = w.moveBox(pos, half, {10, 0, 0});
    CHECK(r.hitWall && approx(pos.x, 3.6f));
    // Sliding along the wall while resting on the ground must not snag.
    r = w.moveBox(pos, half, {0, 0, 3});
    CHECK(!r.hitWall && approx(pos.z, 3) && approx(pos.x, 3.6f));
    // A very fast fall must not pass through a thin floor.
    CollisionWorld thin;
    thin.boxes.push_back({{0, 0, 0}, {5, 0.05f, 5}});
    pos = {0, 10, 0};
    r = thin.moveBox(pos, half, {0, -30, 0});
    CHECK(r.hitGround && approx(pos.y, 0.95f));
    float y = 0;
    CHECK(w.groundBelow({0, 3, 0}, half, y) && approx(y, 0));
    CHECK(w.groundBelow({5, 6, 0}, half, y) && approx(y, 2));
    CHECK(!w.groundBelow({500, 3, 0}, half, y));
}

struct Sim {
    CollisionWorld world = flatWorld();
    CharacterTuning t;
    Character c;
    float dt = 1.0f / 120.0f;
    Sim() { c.teleport({0, 0.9f, 0}); settle(); }
    void settle() { for (int i = 0; i < 30; ++i) c.update(dt, {}, world, t); }
    // Runs for a time with fixed input; returns the highest point reached.
    float run(float seconds, CharacterInput in) {
        float peak = c.pos.y;
        for (float s = 0; s < seconds; s += dt) {
            c.update(dt, in, world, t);
            in.jumpPressed = false;
            if (c.pos.y > peak) peak = c.pos.y;
        }
        return peak;
    }
};

static void testCharacter() {
    {   // Stands still on the ground.
        Sim s;
        CHECK(s.c.grounded && approx(s.c.pos.y, 0.9f));
    }
    {   // Reaches top speed and faces the way it moves.
        Sim s;
        CharacterInput in; in.moveX = 1;
        s.run(1.0f, in);
        CHECK(approx(s.c.vel.x, s.t.runSpeed, 0.01f) && approx(s.c.facing, PI / 2, 0.05f));
        s.run(1.0f, {});
        CHECK(approx(s.c.vel.x, 0));
    }
    {   // A held jump rises about v^2 / 2g.
        Sim s;
        CharacterInput in; in.jumpPressed = true; in.jumpHeld = true;
        float peak = s.run(2.0f, in) - 0.9f;
        float expect = s.t.jumpSpeed * s.t.jumpSpeed / (2 * s.t.gravity);
        CHECK(approx(peak, expect, 0.15f));
        CHECK(s.c.grounded);
    }
    {   // A tapped jump is clearly lower.
        Sim s;
        CharacterInput in; in.jumpPressed = true; in.jumpHeld = false;
        float peak = s.run(2.0f, in) - 0.9f;
        CHECK(peak > 0.3f && peak < 1.5f);
    }
    {   // Double jump goes higher than a single, and there is no third jump.
        Sim s;
        CharacterInput in; in.jumpPressed = true; in.jumpHeld = true;
        float peak = s.run(0.39f, in);                  // near the top of jump one
        in.jumpPressed = true;
        peak = std::fmax(peak, s.run(0.3f, in));
        CHECK(s.c.vel.y > 0);
        float before = s.c.vel.y;
        in.jumpPressed = true;
        s.c.update(s.dt, in, s.world, s.t);
        CHECK(s.c.vel.y < before);                      // third press did nothing
        in.jumpPressed = false;
        peak = std::fmax(peak, s.run(3.0f, in)) - 0.9f;
        CHECK(peak > 4.5f && peak < 5.6f);
    }
    {   // Coyote time: can still jump just after running off a ledge.
        Sim s;
        s.world.boxes.clear();
        s.world.boxes.push_back({{0, -0.5f, 0}, {2, 0.5f, 2}});
        CharacterInput in; in.moveX = 1;
        while (s.c.grounded) s.c.update(s.dt, in, s.world, s.t);
        s.run(0.05f, in);
        in.jumpPressed = true; in.jumpHeld = true;
        s.c.update(s.dt, in, s.world, s.t);
        CHECK(s.c.justJumped && approx(s.c.vel.y, s.t.jumpSpeed, 0.5f));
    }
    {   // Jump buffer: pressing just before landing jumps on landing.
        Sim s;
        s.t.airJumps = 0;
        s.c.teleport({0, 1.3f, 0});
        CharacterInput in; in.jumpHeld = true;
        bool jumped = false;
        for (int i = 0; i < 60 && !jumped; ++i) {
            in.jumpPressed = (i == 12);                 // pressed while still falling
            s.c.update(s.dt, in, s.world, s.t);
            if (i > 12 && s.c.justJumped) jumped = true;
        }
        CHECK(jumped);
    }
    {   // Running jump lands on a 1.5 m step; a 4.5 m pillar needs the double jump.
        Sim s;
        s.world.boxes.push_back({{6, 0.75f, 0}, {2, 0.75f, 2}});
        CharacterInput in; in.moveX = 1;
        s.run(0.1f, in);
        in.jumpPressed = true; in.jumpHeld = true;
        s.run(0.67f, in);                               // lands on the step about now
        s.run(0.5f, {});
        CHECK(s.c.grounded && approx(s.c.pos.y, 1.5f + 0.9f, 0.01f));

        Sim p;
        p.world.boxes.push_back({{5, 2.25f, 0}, {2.5f, 2.25f, 2.5f}});
        in = {}; in.moveX = 1; in.jumpPressed = true; in.jumpHeld = true;
        p.run(0.35f, in);
        in.jumpPressed = true;
        p.run(0.3f, in);                                // second jump clears the top edge
        p.run(1.0f, {});
        CHECK(p.c.grounded && approx(p.c.pos.y, 4.5f + 0.9f, 0.01f));
    }
}

static void testRig() {
    const char* text =
        "part body box 1 1 1  0 1 0  10 20 30\n"
        "part hat  box 1 1 1  0 1 0  10 20 30 parent body\n"
        "anim wave 1.0 loop\n"
        "key 0.0 body 0 1 0  0 0 0\n"
        "key 0.5 body 0 3 0  0 90 0\n";
    Rig rig;
    std::string err;
    CHECK(rig.load(DataFile::fromString(text), &err));
    CHECK(rig.parts.size() == 2 && rig.parts[1].parent == 0 && rig.parts[0].color.g == 20);
    std::vector<PartPose> pose;
    rig.sample(0, 0.25f, pose);
    Vec3 fwd = pose[0].rot.toMat4().transformPoint({0, 0, 1});   // turned 45 degrees about y
    CHECK(approx(pose[0].pos.y, 2) && approx(fwd.x, std::sin(PI / 4)) && approx(fwd.z, std::cos(PI / 4)));
    rig.sample(0, 0.75f, pose);                         // wraps from last key back to first
    CHECK(approx(pose[0].pos.y, 2));
    CHECK(approx(pose[1].pos.y, 1));                      // no keys: rest pose

    Animator a;
    a.setRig(&rig);
    a.play("wave");
    for (int i = 0; i < 60; ++i) a.update(1.0f / 120.0f); // to t = 0.5
    std::vector<Mat4> m;
    a.matrices(Mat4::translate({10, 0, 0}), m);
    CHECK(m.size() == 2);
    Vec3 body = m[0].transformPoint({0, 0, 0});
    Vec3 hat = m[1].transformPoint({0, 0, 0});
    CHECK(approx(body.x, 10) && approx(body.y, 3, 0.01f));
    CHECK(approx(hat.y, 4, 0.01f));                       // child rides on its parent

    Rig bad;
    CHECK(!bad.load(DataFile::fromString("part a box 1 1 1 0 0 0 1 2 3\nkey 0 a 0 0 0 0 0 0\n"), &err));
    CHECK(err.find("line 2") != std::string::npos);
    CHECK(!bad.load(DataFile::fromString("part a blob 1 1 1 0 0 0 1 2 3\n"), &err));
}

static void testPoseBetweenSteps() {
    // Drawing between two fixed steps shows the pose partway between them.
    const char* text =
        "part arm box 1 1 1  0 0 0  9 9 9\n"
        "anim swing 1 once\n"
        "rot 0 arm 0 0 0\n"
        "rot 1 arm 0 0 90\n";
    Rig rig;
    CHECK(rig.load(DataFile::fromString(text)));
    Animator a;
    a.blendTime = 0;
    a.setRig(&rig);
    a.play("swing");
    a.update(0.25f);                       // 22.5 degrees
    a.snapshot();
    a.update(0.25f);                       // 45 degrees
    std::vector<Mat4> m;
    auto angle = [&](float alpha) {
        a.matrices(Mat4::identity(), m, alpha);
        Vec3 x = m[0].transformPoint(Vec3(1, 0, 0));
        return std::atan2(x.y, x.x) * 180.0f / PI;
    };
    CHECK(approx(angle(0.0f), 22.5f, 0.5f) && approx(angle(0.5f), 33.75f, 0.5f) && approx(angle(1.0f), 45.0f, 0.5f));
    CHECK(approx(angle(1.0f), [&] { a.matrices(Mat4::identity(), m); Vec3 x = m[0].transformPoint(Vec3(1, 0, 0)); return std::atan2(x.y, x.x) * 180.0f / PI; }(), 0.01f));
}

static void testMeshAndBones() {
    // Grim's converted model.
    std::vector<MeshData> meshes;
    std::string err;
    CHECK(loadMeshFile(std::string(ASSETS_DIR) + "/platformer/grim/grim.mesh", meshes, &err));
    CHECK(meshes.size() == 26);
    size_t tris = 0;
    bool glow = false, sane = true;
    for (const auto& m : meshes) {
        tris += m.vertexCount() / 3;
        CHECK(m.vertexCount() % 3 == 0 && m.normals.size() == m.positions.size() && m.colors.size() == m.vertexCount() * 4);
        for (size_t i = 0; i < m.positions.size(); ++i)
            if (!std::isfinite(m.positions[i]) || std::fabs(m.positions[i]) > 3) sane = false;
        for (size_t i = 3; i < m.colors.size(); i += 4) if (m.colors[i] == 250) glow = true;
    }
    CHECK(tris > 200000 && sane && glow);                // the eye flames are marked as glowing
    CHECK(!loadMeshFile(std::string(ASSETS_DIR) + "/platformer/grim.txt", meshes, &err) && !err.empty());

    {   // Hara: her own model, every piece on a bone of her rig, eyes and fire glowing.
        RigModel hara;
        CHECK(hara.load(std::string(ASSETS_DIR) + "/platformer/hara/hara.txt", &err));
        CHECK(hara.meshes().size() == 45);
        bool haraGlow = false, haraSane = true;
        size_t haraTris = 0;
        for (const auto& m : hara.meshes()) {
            haraTris += m.vertexCount() / 3;
            CHECK(hara.rig.findPart(m.name) >= 0);
            for (size_t i = 0; i < m.positions.size(); ++i)
                if (!std::isfinite(m.positions[i]) || std::fabs(m.positions[i]) > 1.5f) haraSane = false;
            for (size_t i = 3; i < m.colors.size(); i += 4) if (m.colors[i] == 250) haraGlow = true;
        }
        CHECK(haraTris > 200000 && haraSane && haraGlow);
        for (const char* a : {"perch", "shoot", "hop", "flinch"}) CHECK(hara.rig.findAnim(a) >= 0);
        // Her mouth (where fireballs leave) is in front of and above her body.
        Animator an;
        an.setRig(&hara.rig);
        an.play("perch", true);
        an.update(1.0f);
        std::vector<Mat4> mats;
        an.matrices(Mat4::identity(), mats);
        Vec3 muzzle = mats[hara.rig.findPart("hara_muzzle")].transformPoint(Vec3());
        CHECK(muzzle.z > 0.2f && muzzle.y > 0.0f && std::fabs(muzzle.x) < 0.03f);
        // Draped over his shoulder: her tail hangs straight down.
        Vec3 tip = mats[hara.rig.findPart("hara_tail_24")].transformPoint(Vec3());
        CHECK(tip.y < -0.5f);   // her tail hangs down his back
    }

    // Bones, rest rotations, rotation-only keys.
    const char* text =
        "bone hip 0 1 0\n"
        "bone arm 1 0 0 parent hip rot 0 0 90\n"
        "part fist box 0.2 0.2 0.2  1 0 0  9 9 9 parent arm\n"
        "anim bend 1 once\n"
        "rot 0 arm 0 0 0\n"
        "rot 1 arm 0 0 90\n";
    Rig rig;
    CHECK(rig.load(DataFile::fromString(text, "test.txt"), &err));
    CHECK(rig.parts.size() == 3 && !rig.parts[0].visible && rig.parts[2].visible);
    CHECK(approx(rig.parts[1].restRot.z, 90));
    Animator a;
    a.blendTime = 0;
    a.setRig(&rig);
    std::vector<Mat4> m;
    a.matrices(Mat4::identity(), m);                     // rest pose: arm turned 90, fist above it
    Vec3 fist = m[2].transformPoint({0, 0, 0});
    CHECK(approx(fist.x, 1) && approx(fist.y, 2));
    a.play("bend");
    a.update(0.5f);
    a.matrices(Mat4::identity(), m);                     // halfway: 45 degrees
    fist = m[2].transformPoint({0, 0, 0});
    CHECK(approx(fist.x, 1 + std::cos(PI / 4)) && approx(fist.y, 1 + std::sin(PI / 4)));
    Rig bad;
    CHECK(!bad.load(DataFile::fromString("bone a 0 0 0 parent nobody\n", "x.txt"), &err));
    CHECK(err.find("x.txt line 1") != std::string::npos);
    CHECK(!bad.load(DataFile::fromString("bone a 0 0 0 wobble\n"), &err));

    // Restarting the current animation, or not.
    a.update(0.25f);                                     // t = 0.75
    a.play("bend");
    a.update(0);
    a.matrices(Mat4::identity(), m);
    CHECK(m[2].transformPoint({0, 0, 0}).y > 1.85f);     // kept going
    a.play("bend", true);
    a.update(0);
    a.matrices(Mat4::identity(), m);
    CHECK(approx(m[2].transformPoint({0, 0, 0}).x, 2));  // back to the first key

    // Grim stays above the floor in his grounded moves (the roll and landing
    // included), measured on his model.
    {
        RigModel gm;
        std::string e2;
        CHECK(gm.load(std::string(ASSETS_DIR) + "/platformer/grim.txt", &e2));
        std::vector<Mat4> mm;
        for (const char* an : {"idle", "run", "land", "roll"}) {
            int ai = gm.rig.findAnim(an);
            CHECK(ai >= 0);
            if (ai < 0) continue;
            float lowest = 10;
            for (float t = 0; t <= gm.rig.anims[ai].duration + 1e-4f; t += 0.01f) {
                Animator a;
                a.blendTime = 0;
                a.setRig(&gm.rig);
                a.play(an);
                a.update(t);
                a.matrices(Mat4::identity(), mm);
                for (const auto& mesh : gm.meshes()) {
                    int p = gm.rig.findPart(mesh.name);
                    if (p < 0) continue;
                    for (size_t v = 0; v < mesh.positions.size(); v += 3 * 17)
                        lowest = std::fmin(lowest, mm[p].transformPoint({mesh.positions[v], mesh.positions[v + 1], mesh.positions[v + 2]}).y);
                }
            }
            if (lowest < -0.05f) std::printf("%s goes %.3f below the floor\n", an, -lowest);
            CHECK(lowest > -0.05f);
        }
    }

    // Grim's rig file: includes the generated bones, hangs the scythe on his hand.
    RigModel grim;
    err.clear();
    bool grimOk = grim.load(std::string(ASSETS_DIR) + "/platformer/grim.txt", &err);
    if (!grimOk) std::printf("grim.txt: %s\n", err.c_str());
    CHECK(grimOk);
    // grim.txt, bones.txt, the scythe file, its bones, and two mesh files.
    CHECK(grim.hasMeshes() && grim.files().size() == 6);
    CHECK(grim.meshes().size() == 26 + 3);               // Grim's 26 bones with meshes, the scythe's 3
    int scythe = grim.rig.findPart("scythe"), hand = grim.rig.findPart("hand.R");
    CHECK(scythe >= 0 && hand >= 0 && grim.rig.parts[scythe].parent == hand);
    for (const char* name : {"idle", "run", "jump", "fall"}) CHECK(grim.rig.findAnim(name) >= 0);

    // The swing carries the blade across Grim's front from his right to his left,
    // with both hands on the shaft: the left fist stays on the primary grip.
    Animator g;
    g.blendTime = 0;
    g.setRig(&grim.rig);
    int sj = grim.rig.findPart("scythe"), lh = grim.rig.findPart("hand.L");
    int primary = grim.rig.findPart("scythe_Socket_Grip_Primary");
    CHECK(sj >= 0 && lh >= 0 && primary >= 0);
    float prevAngle = -10, worstGrip = 0;
    bool sweepsLeft = true, inFront = false;
    for (float t = 0.0f; t <= 0.36f; t += 0.01f) {
        g.setRig(&grim.rig);
        g.play("light_1");
        g.update(t);
        g.matrices(Mat4::identity(), m);
        Vec3 fist = m[lh].transformPoint({0.12f, -0.075f, 0});
        Vec3 o = m[sj].transformPoint({0, 0, 0}), axis = m[sj].transformPoint({0, 1, 0}) - o;
        worstGrip = std::fmax(worstGrip, length(fist - (o + axis * dot(fist - o, axis))));
        if (t < 0.08f || t > 0.24f) continue;
        Vec3 tip = m[sj].transformPoint({0, 1.25f, 0.9f});   // out on the blade, in the scythe's frame
        float angle = std::atan2(tip.x, tip.z);            // 0 = straight ahead, + = Grim's left
        if (angle < prevAngle - 0.05f) sweepsLeft = false;
        if (std::fabs(angle) < 0.6f && tip.z > 1.0f && tip.y > 0.3f && tip.y < 2.2f) inFront = true;
        prevAngle = angle;
    }
    CHECK(sweepsLeft && inFront);

    // Every attack: both fists on the shaft (and sliding along it), feet
    // planted, blade above the floor.
    const MeshData* blade = nullptr;
    for (const auto& mm : grim.meshes()) if (mm.name == "scythe_weapon_master") blade = &mm;
    CHECK(blade != nullptr);
    int wm = grim.rig.findPart("scythe_weapon_master"), fr = grim.rig.findPart("foot.R"), fl = grim.rig.findPart("foot.L");
    int rh = grim.rig.findPart("hand.R");
    for (const char* atk : {"light_1", "light_2", "light_3", "light_heavy", "heavy_1", "heavy_2"}) {
        int ai = grim.rig.findAnim(atk);
        CHECK(ai >= 0);
        if (ai < 0 || !blade) continue;
        float dur = grim.rig.anims[ai].duration, drift = 0, lowest = 10, footMove = 0;
        float minAlong = 10, maxAlong = -10, minGap = 10, slideMin = 10, slideMax = -10;
        float forearmsClosest = 10, fistToChest = 10;
        int faR = grim.rig.findPart("forearm.R"), faL = grim.rig.findPart("forearm.L"), tor = grim.rig.findPart("torso");
        Vec3 foot0[2];
        for (float t = 0; t <= dur + 1e-4f; t += 0.01f) {
            Animator an;
            an.blendTime = 0;
            an.setRig(&grim.rig);
            an.play(atk);
            an.update(t);
            an.matrices(Mat4::identity(), m);
            // Where each fist is along the shaft, and how far off its line.
            Vec3 o = m[sj].transformPoint({0, 0, 0});
            Vec3 axis = m[sj].transformPoint({0, 1, 0}) - o;
            float along[2];
            Vec3 fists[2] = {m[lh].transformPoint({0.12f, -0.075f, 0}), m[rh].transformPoint({-0.12f, -0.075f, 0})};
            for (int q = 0; q < 2; ++q) {
                along[q] = dot(fists[q] - o, axis);
                drift = std::fmax(drift, length(fists[q] - (o + axis * along[q])));
                minAlong = std::fmin(minAlong, along[q]);
                maxAlong = std::fmax(maxAlong, along[q]);
            }
            minGap = std::fmin(minGap, along[1] - along[0]);    // right fist above the left
            // Clean arms: the forearms pass each other rather than through, and
            // the fists stay off the chest.
            Vec3 aR0 = m[faR].transformPoint({0, 0, 0}), aR1 = m[rh].transformPoint({0, 0, 0});
            Vec3 aL0 = m[faL].transformPoint({0, 0, 0}), aL1 = m[lh].transformPoint({0, 0, 0});
            for (int i = 0; i <= 8; ++i)
                for (int j = 0; j <= 8; ++j)
                    forearmsClosest = std::fmin(forearmsClosest, length(lerp(aR0, aR1, i / 8.0f) - lerp(aL0, aL1, j / 8.0f)));
            Vec3 chest = m[tor].transformPoint({0, 0.25f, 0.05f});
            fistToChest = std::fmin(fistToChest, std::fmin(length(fists[0] - chest), length(fists[1] - chest)));
            slideMin = std::fmin(slideMin, along[1]);
            slideMax = std::fmax(slideMax, along[1]);
            for (size_t v = 0; v < blade->positions.size(); v += 3 * 11) {
                Vec3 p = m[wm].transformPoint({blade->positions[v], blade->positions[v + 1], blade->positions[v + 2]});
                lowest = std::fmin(lowest, p.y);
            }
            Vec3 f[2] = {m[fr].transformPoint({0, 0, 0}), m[fl].transformPoint({0, 0, 0})};
            if (t == 0) { foot0[0] = f[0]; foot0[1] = f[1]; }
            if (std::string(atk) != "light_3")           // the spin pivots on its feet
                footMove = std::fmax(footMove, std::fmax(length(f[0] - foot0[0]), length(f[1] - foot0[1])));
            lowest = std::fmin(lowest, std::fmin(f[0].y, f[1].y) - 0.23f);   // soles sit 0.23 below the ankle
        }
        // During the attack's hit window the blade travels edge first: a point on
        // the blade moves the way the blade faces.
        {
            DataFile af;
            af.load(std::string(ASSETS_DIR) + "/platformer/attacks.txt");
            AttackSet set;
            std::string aerr;
            CHECK(set.load(af, &aerr));
            int k = -1;
            for (size_t q = 0; q < set.attacks.size(); ++q) if (set.attacks[q].anim == atk) k = static_cast<int>(q);
            CHECK(k >= 0);
            if (k >= 0) {
                const AttackDef& ad = set.attacks[k];
                int edgeFirst = 0, samples = 0;
                float worst = 1;
                for (float u = ad.hitFrom; u <= ad.hitTo + 1e-4f; u += 0.02f) {
                    float t = u * dur;
                    Vec3 p[2], facing;
                    for (int j = 0; j < 2; ++j) {
                        Animator an;
                        an.blendTime = 0;
                        an.setRig(&grim.rig);
                        an.play(atk);
                        an.update(t + j * 0.01f);
                        an.matrices(Mat4::identity(), m);
                        p[j] = m[sj].transformPoint({0, 1.1f, 0.6f});      // out on the blade
                        if (j == 0) facing = m[sj].transformPoint({0, 0, 1}) - m[sj].transformPoint({0, 0, 0});
                    }
                    Vec3 v = p[1] - p[0];
                    if (length(v) < 1e-4f) continue;               // not moving: nothing to judge
                    float c = dot(v, facing) / (length(v) * length(facing));
                    worst = std::fmin(worst, c);
                    ++samples;
                    if (c > 0.3f) ++edgeFirst;
                }
                if (edgeFirst * 10 < samples * 9)
                    std::printf("%s: blade edge first in %d of %d samples (worst %.2f)\n", atk, edgeFirst, samples, worst);
                CHECK(samples > 3 && edgeFirst * 10 >= samples * 9);
            }
        }
        bool onShaft = drift < 0.12f && minAlong > -0.70f && maxAlong < 1.15f && minGap > 0.15f;
        bool cleanArms = forearmsClosest > 0.07f && fistToChest > 0.15f;
        if (!cleanArms) std::printf("%s: forearms come within %.3f, a fist within %.3f of the chest\n", atk, forearmsClosest, fistToChest);
        CHECK(cleanArms);
        bool slides = slideMax - slideMin > 0.3f;
        if (!onShaft || !slides || lowest < -0.03f || footMove > 0.03f)
            std::printf("%s: fist off shaft %.3f, hands from %.2f to %.2f, gap %.2f, slide %.2f, lowest %.3f, feet moved %.3f\n",
                        atk, drift, minAlong, maxAlong, minGap, slideMax - slideMin, lowest, footMove);
        CHECK(onShaft && slides && lowest > -0.03f && footMove < 0.03f);
    }
    if (worstGrip > 0.12f) std::printf("left fist drifts %.3f m off the shaft\n", worstGrip);
    CHECK(worstGrip < 0.12f);

    // Either scythe can be carried: swap the include line and it still loads.
    {
        std::string dir = std::string(ASSETS_DIR) + "/platformer/";
        std::ifstream in(dir + "grim.txt");
        std::stringstream ss;
        ss << in.rdbuf();
        std::string text = ss.str();
        size_t at = text.find("include scythes/grim_scythe.txt");
        CHECK(at != std::string::npos);
        text.replace(at, std::string("include scythes/grim_scythe.txt").size(), "include scythes/deaths_scythe.txt");
        std::string tmp = dir + "_test_deaths_scythe.txt";
        { std::ofstream o(tmp); o << text; }
        RigModel deaths;
        err.clear();
        bool ok = deaths.load(tmp, &err);
        if (!ok) std::printf("deaths scythe: %s\n", err.c_str());
        CHECK(ok && deaths.meshes().size() == 26 && deaths.rig.findPart("blade_tip") >= 0);
        std::remove(tmp.c_str());
    }
}

struct CountingScene : Scene {
    int steps = 0, presses = 0, entered = 0;
    void onEnter(Engine&) override { ++entered; }
    void fixedUpdate(Engine&, float, const Input& in) override { ++steps; if (in.jumpPressed) ++presses; }
    void draw(Engine&, Renderer&, float) override {}
};

static void testEngine() {
    Engine e;
    auto owned = std::make_unique<CountingScene>();
    CountingScene* a = owned.get();
    e.push(std::move(owned));
    Input in;
    in.jumpPressed = true;
    CHECK(e.frame(0.001f, in) == 0 && in.jumpPressed);   // press kept until a step runs
    CHECK(e.frame(1.0f / 60.0f, in) == 2);
    CHECK(a->steps == 2 && a->presses == 1 && !in.jumpPressed && a->entered == 1);

    auto mini = std::make_unique<CountingScene>();       // a "minigame" on top
    CountingScene* b = mini.get();
    e.push(std::move(mini));
    e.frame(1.0f / 120.0f + 1e-4f, in);
    CHECK(e.sceneCount() == 2 && b->steps == 1 && a->steps == 2);
    e.pop();
    e.frame(1.0f / 120.0f + 1e-4f, in);
    CHECK(e.sceneCount() == 1 && a->steps == 3);
}

struct NullRenderer : Renderer {
    int shapes = 0, texts = 0;
    bool finite = true;
    void setClearColor(Color) override {}
    void setCamera(const Vec3& p, const Vec3& t, float) override {
        if (!std::isfinite(p.x + p.y + p.z + t.x + t.y + t.z)) finite = false;
    }
    void drawShape(Shape, const Mat4& m, Color) override {
        ++shapes;
        for (float v : m.m) if (!std::isfinite(v)) finite = false;
    }
    int meshes = 0, meshDraws = 0;
    int uploadMesh(const MeshData&) override { return meshes++; }
    void releaseMesh(int) override {}
    void drawMesh(int, const Mat4& m, Color) override {
        ++meshDraws;
        for (float v : m.m) if (!std::isfinite(v)) finite = false;
    }
    void drawText(const std::string&, int, int, int, Color) override { ++texts; }
    int rects = 0;
    void drawRect(int, int, int, int, Color) override { ++rects; }
    bool project(const Vec3&, float& x, float& y) const override { x = 640; y = 360; return true; }
    int screenWidth() const override { return 1280; }
    int screenHeight() const override { return 720; }
};

static void testGame() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    NullRenderer r;
    const float frame = 1.0f / 60.0f;

    // The shipped data files load cleanly.
    if (!g->error().empty()) std::printf("data error: %s\n", g->error().c_str());
    CHECK(g->error().empty());
    CHECK(g->demons.size() == 35 && g->world.boxes.size() > 5);   // 12, three packs of Soul Bats (13), 5 red ones, 5 hounds
    int totalSouls = 0;
    for (const auto& d : g->demons) totalSouls += d.souls;
    CHECK(totalSouls == 49);
    // Twelve kinds of enemy, each coloured differently from the one before,
    // and every one with its own model: no stand-ins left in the game.
    CHECK(g->demonTypes.size() == 12);
    for (size_t k = 1; k < g->demonTypes.size(); ++k) {
        const auto& a = g->demonTypes[k - 1];
        const auto& b = g->demonTypes[k];
        CHECK(a.body.r != b.body.r || a.body.g != b.body.g || a.body.b != b.body.b);
    }
    for (const auto& t : g->demonTypes) CHECK(!t.model.empty());
    for (const char* gone : {"brute", "wraith", "tyrant"}) CHECK(g->demonTypeIndex(gone) < 0);

    // No demon starts buried in a block, and each hovers just above a surface.
    for (const auto& d : g->demons) {
        float sz = g->demonTypes[d.type].size;
        Vec3 body = Vec3(0.45f, 0.4f, 0.45f) * sz;
        Vec3 p = d.home;
        g->world.moveBox(p, body, {0, -0.001f, 0});
        CHECK(approx(p.y, d.home.y, 0.01f));
        float y = 0;
        float most = g->demonTypes[d.type].ranged ? 3.0f : 2.0f;   // shooters hang higher
        CHECK(g->world.groundBelow(d.home, body, y) && d.home.y - y > 0.6f * sz && d.home.y - y < most);
    }

    // Grim lands, and the scene draws the level, the demons and Grim.
    for (auto& d : g->demons) d.alive = false;           // keep demons out of this part
    for (int i = 0; i < 60; ++i) e.frame(frame, in);
    CHECK(g->player.grounded && approx(g->player.pos.y, 0.9f, 0.01f));
    in.restartPressed = true;
    e.frame(frame, in);
    CHECK(g->demonsAlive() == 35);
    e.draw(r);
    CHECK(r.shapes > 40 && r.meshDraws > 300 && r.texts >= 2 && r.finite);   // the level, the demons (all meshes), Grim

    // Walking up to the first demon (a Soul Bat): it circles, rears back as a
    // warning, lunges and bites, which hurts Grim and knocks him back, with
    // the red splash and a damage number.
    in.moveY = 1;
    bool knocked = false, warned = false, lunged = false;
    for (int i = 0; i < 480 && !knocked; ++i) {
        if (i == 50) in.moveY = 0;
        e.frame(frame, in);
        const std::string& a = g->demons[0].anim.current();
        if (a == "windup") warned = true;
        if (a == "lunge" && warned) lunged = true;
        if (g->player.vel.y > 3.0f) knocked = true;
    }
    in.moveY = 0;
    CHECK(knocked && warned && lunged);
    CHECK(g->soulsCollected == 0 && g->demonsAlive() == 35);
    CHECK(approx(g->health, g->maxHealth - g->demonTypes[g->demonTypeIndex("soul_bat")].damage));
    CHECK(g->particles.list.size() > 20 && !g->damageNumbers.empty());
    CHECK(g->invulnerable());
    g->godMode = true;                                   // the rest of this test is about attacking

    // Swings once from 'from', facing 'facing', holding Grim still until the
    // swing is over. Returns the number of steps until the first hit landed
    // (the target's hp dropped or it died), or -1.
    auto swingFrom = [&](const Vec3& from, float facing, ReaperScene::Demon* target) {
        int hitAt = -1, steps = 0;
        int hp0 = target ? target->hp : 0;
        bool alive0 = target ? target->alive : false;
        g->player.teleport(from);
        g->player.facing = facing;
        in.attackPressed = true;
        do {
            e.frame(frame, in);
            g->player.teleport(from);
            g->player.facing = facing;
            ++steps;
            if (target && hitAt < 0 && (target->hp < hp0 || target->alive != alive0)) hitAt = steps;
        } while (g->attacking() && steps < 120);
        return hitAt;
    };

    // A swing kills a one-hit demon in front of Grim, partway into the swing
    // (not on the first frame); its soul flies to him.
    in.restartPressed = true;
    e.frame(frame, in);
    auto& d0 = g->demons[0];
    d0.maxHp = d0.hp = 1;                                // a one-hit demon, for this check
    int hitAt = swingFrom(d0.home + Vec3(0, -0.3f, 2.0f), PI, &d0);  // PI faces -z, toward the demon
    CHECK(!d0.alive && g->souls.size() == 1);
    CHECK(hitAt >= 4 && hitAt <= 18);                    // 60 fps frames: partway into a 0.36 s swing
    for (int i = 0; i < 120; ++i) { g->player.teleport(g->player.pos); e.frame(frame, in); }
    CHECK(g->soulsCollected == 1 && g->souls.empty());

    // A demon behind Grim is not hit.
    auto& d1 = g->demons[1];
    swingFrom(d1.pos + Vec3(0, -0.3f, 2.0f), 0, &d1);   // facing away
    CHECK(d1.alive && d1.hp == d1.maxHp);

    // One press is one swing: holding still afterwards does not swing again.
    CHECK(!g->attacking());

    // The Soul Bear at the top takes one light hit per point of health and
    // releases its five souls.
    auto& boss = g->demons[11];
    CHECK(boss.type == g->demonTypeIndex("soul_bear") && boss.maxHp == 20 && boss.souls == 5);
    int before = g->soulsCollected;
    const int hits = boss.maxHp;
    for (int hit = 0; hit < hits; ++hit) {
        for (int i = 0; i < 40; ++i) e.frame(frame, in); // let the combo lapse: one light at a time
        boss.stun = 10;                                  // hold it still (and on its platform)
        boss.push = Vec3();
        boss.pos = boss.home;
        swingFrom(boss.pos + Vec3(0, 0, 2.0f), PI, &boss);
        CHECK(boss.alive == (hit < hits - 1) && (!boss.alive || boss.hp == hits - 1 - hit));
    }
    for (int i = 0; i < 180; ++i) {
        g->player.teleport(g->player.pos);               // hold still in the air
        e.frame(frame, in);
    }
    CHECK(!boss.alive && g->soulsCollected >= before + 5);   // (a nearby demon may join in and fall too)

    // Changing an attack's time in attacks.txt stretches its hit window with it.
    for (int i = 0; i < 40; ++i) e.frame(frame, in);     // let any combo lapse
    int l1 = g->attacks.find("light_1");
    float oldTime = g->attacks.attacks[l1].time;
    g->attacks.attacks[l1].time = oldTime * 2;
    auto& d2 = g->demons[1];                             // the Soul Bat left alone earlier
    CHECK(d2.alive && d2.hp == d2.maxHp);
    d2.maxHp = d2.hp = 1;                                // a one-hit demon, held still, for this check
    d2.stun = 10;
    d2.push = Vec3();
    hitAt = swingFrom(d2.pos + Vec3(0, -0.3f, 2.0f), PI, &d2);
    CHECK(!d2.alive && hitAt >= 10 && hitAt <= 35);
    g->attacks.attacks[l1].time = oldTime;

    // Grim is drawn from his model's meshes, plus his scythe's pieces, and
    // Hara from hers; without Hara, just Grim.
    NullRenderer r2;
    e.draw(r2);
    g->haraWithGrim = false;
    NullRenderer r3;
    e.draw(r3);
    CHECK(r2.meshDraws - r3.meshDraws == 45 && r3.meshDraws >= 29 && r2.finite && r3.finite);   // Hara's 45 pieces
    g->haraWithGrim = true;

    // Killing everything finishes the level with every soul collected.
    for (size_t k = 0; k < g->demons.size(); ++k) {
        auto& d = g->demons[k];
        for (int tries = 0; tries < 16 && d.alive; ++tries) {
            d.stun = 10;                                 // held still: bats in a pack fly round him
            d.push = Vec3();
            swingFrom(d.pos + Vec3(0, 0, 2.0f + 0.4f * g->demonTypes[d.type].size), PI, &d);
        }
        CHECK(!d.alive);
    }
    for (int i = 0; i < 300; ++i) { g->player.teleport(g->player.pos); e.frame(frame, in); }
    CHECK(g->finished() && g->soulsCollected == totalSouls);
    e.draw(r);
    CHECK(r.finite);
}

static void testCombos() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    for (auto& d : g->demons) d.alive = false;           // an empty yard
    g->godMode = true;                                   // this test is about attacking
    for (int i = 0; i < 30; ++i) e.frame(frame, in);

    auto name = [&]() { return g->currentAttack() ? g->currentAttack()->name : std::string("-"); };
    auto waitUntil = [&](float progress) {
        for (int i = 0; i < 200 && g->attacking() && g->attackProgress() < progress; ++i) e.frame(frame, in);
    };
    auto waitIdle = [&]() { for (int i = 0; i < 200 && g->attacking(); ++i) e.frame(frame, in); };
    // Plays a combo, pressing each button partway through the attack before.
    auto play = [&](const std::vector<int>& presses) {
        for (int i = 0; i < 60; ++i) e.frame(frame, in); // let any earlier combo lapse
        std::vector<std::string> seen;
        for (size_t k = 0; k < presses.size(); ++k) {
            if (k > 0) waitUntil(0.35f);
            (presses[k] ? in.heavyPressed : in.attackPressed) = true;
            e.frame(frame, in);
            if (k > 0) waitUntil(0.9f);                  // the remembered press takes over
            seen.push_back(name());
        }
        waitIdle();
        return seen;
    };
    // Light, light, light.
    std::vector<std::string> lll = play({0, 0, 0});
    CHECK(lll == std::vector<std::string>({"light_1", "light_2", "light_3"}));
    CHECK(g->comboText() == "Light > Light > Light");
    // Light, light, heavy.
    std::vector<std::string> llh = play({0, 0, 1});
    CHECK(llh == std::vector<std::string>({"light_1", "light_2", "light_heavy"}));
    CHECK(g->comboText() == "Light > Light > Heavy");
    // Heavy, heavy.
    std::vector<std::string> hh = play({1, 1});
    CHECK(hh == std::vector<std::string>({"heavy_1", "heavy_2"}));
    // After a finisher, the next press starts a new combo.
    for (int i = 0; i < 5; ++i) e.frame(frame, in);
    in.attackPressed = true;
    e.frame(frame, in);
    CHECK(name() == "light_1" && g->comboText() == "Light");
    waitIdle();

    // A press just after an attack ends still continues the combo...
    for (int i = 0; i < 10; ++i) e.frame(frame, in);     // 0.17 s, inside the 0.3 s window
    in.attackPressed = true;
    e.frame(frame, in);
    CHECK(name() == "light_2");
    waitIdle();
    // ...but not once the window has passed.
    for (int i = 0; i < 30; ++i) e.frame(frame, in);
    in.attackPressed = true;
    e.frame(frame, in);
    CHECK(name() == "light_1");
    // A press very early in an attack is remembered until it can follow up.
    for (int i = 0; i < 3; ++i) e.frame(frame, in);
    in.attackPressed = true;
    e.frame(frame, in);
    CHECK(name() == "light_1");
    waitUntil(0.9f);
    CHECK(name() == "light_2");
    waitIdle();

    // Heavy hits harder; the spin hits behind him; attacks step him forward.
    // (Just him and the bear: the red Soul Bats nearby would shoot him.)
    for (int i = 0; i < 60; ++i) e.frame(frame, in);
    for (auto& o : g->demons) o.alive = false;
    g->enemyShots.clear();
    auto& boss = g->demons[11];
    boss.alive = true;
    boss.hp = boss.maxHp;
    boss.stun = 10;                                      // hold it still for the test
    boss.push = Vec3();
    boss.pos = boss.home;
    g->player.teleport(boss.pos + Vec3(0, 0.05f, 2.4f));   // standing on its platform
    g->player.facing = 0;                                // facing away: the heavy turns him round
    Vec3 start = g->player.pos;
    in.heavyPressed = true;
    e.frame(frame, in);
    CHECK(name() == "heavy_1");
    CHECK(std::fabs(wrapAngle(g->player.facing - PI)) < 0.05f);
    while (g->attacking()) { e.frame(frame, in); boss.push = Vec3(); }
    CHECK(boss.alive && boss.hp == boss.maxHp - 2);
    CHECK(length(g->player.pos - start) > 0.1f && length(g->player.pos - start) < 1.5f);

    for (int i = 0; i < 60; ++i) e.frame(frame, in);
    auto& d = g->demons[0];
    d.alive = true;
    d.maxHp = d.hp = 1;                                  // a one-hit demon, for this check
    d.stun = 10;
    d.push = Vec3();
    Vec3 behind = d.pos + Vec3(0, -0.3f, -1.8f);
    // light, light, then the spin: start facing the demon, then turn away for the spin.
    std::vector<std::string> seen;
    g->player.teleport(behind);
    in.attackPressed = true;
    e.frame(frame, in);
    waitUntil(0.35f);
    in.attackPressed = true;
    e.frame(frame, in);
    waitUntil(0.9f);
    CHECK(name() == "light_2");
    bool killed = !d.alive;
    d.alive = true;
    d.hp = d.maxHp;
    waitUntil(0.35f);
    in.attackPressed = true;
    e.frame(frame, in);
    waitUntil(0.9f);
    CHECK(name() == "light_3");
    g->player.facing += PI;                              // the demon is now right behind him
    while (g->attacking()) { e.frame(frame, in); d.push = Vec3(); }
    CHECK(killed && !d.alive);
}

static void testCombat() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    for (auto& d : g->demons) d.alive = false;
    for (int i = 0; i < 60; ++i) e.frame(frame, in);
    CHECK(g->player.grounded && approx(g->health, 100));
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };

    // A demon's touch: its kind's damage, the splash, then a grace period.
    // No kind in the game hurts by touch any more (they bite, slash or shoot),
    // but the rule stays for a new kind without attack=: for this test the
    // Soul Bats (demons 0 and 4 here) are made touchers.
    int toucher = g->demonTypeIndex("soul_bat");
    g->demonTypes[toucher].swoop = false;
    auto& d = g->demons[4];
    CHECK(d.type == toucher && g->demons[0].type == toucher);
    d.alive = true;
    d.hp = d.maxHp;
    d.stun = 0;
    d.cooldown = 0;
    d.pos = g->player.pos + Vec3(0, 0.2f, 0.5f);         // right in his face
    e.frame(frame, in);
    float dmg = g->demonTypes[toucher].damage;
    CHECK(approx(g->health, 100 - dmg));
    CHECK(g->particles.list.size() > 30 && g->screenFlash() > 0.5f && g->invulnerable());
    bool redNumber = false;
    for (const auto& n : g->damageNumbers) if (n.color.r > 200 && n.color.g < 120) redNumber = true;
    CHECK(redNumber);
    run(10);
    CHECK(g->animation() == "hurt");
    // Another demon right there while he cannot be hurt: no damage.
    auto& d2 = g->demons[0];
    d2.alive = true;
    d2.hp = d2.maxHp;
    d2.stun = d2.cooldown = 0;
    d2.pos = g->player.pos + Vec3(0.3f, 0, 0);
    e.frame(frame, in);
    CHECK(approx(g->health, 100 - dmg));
    d2.alive = false;
    d.alive = false;
    run(90);                                             // the grace period wears off
    CHECK(!g->invulnerable());

    // Dodge roll: goes the way the stick points, covers ground, and while
    // rolling he cannot be hurt.
    run(30);
    Vec3 start = g->player.pos;
    in.moveX = 1;                                        // push right
    in.dodgePressed = true;
    e.frame(frame, in);
    in.moveX = 0;
    CHECK(g->rolling());
    run(3);
    CHECK(g->invulnerable() && g->animation() == "roll");
    d2.alive = true;
    d2.hp = d2.maxHp;
    d2.stun = d2.cooldown = 0;
    float before = g->health;
    for (int i = 0; i < 12; ++i) { d2.pos = g->player.pos; e.frame(frame, in); }
    CHECK(approx(g->health, before));                    // rolled straight through it
    d2.alive = false;
    run(30);
    CHECK(!g->rolling());
    Vec3 moved = g->player.pos - start;
    CHECK(length(moved) > 3.0f && length(moved) < 6.5f);
    CHECK(dot(moved, g->camera.right()) / length(moved) > 0.9f);

    // A roll can cut off the end of an attack, but not its swing.
    run(30);
    in.attackPressed = true;
    e.frame(frame, in);
    CHECK(g->attacking());
    in.dodgePressed = true;
    e.frame(frame, in);
    CHECK(g->attacking() && !g->rolling());              // mid-swing: no
    while (g->attacking() && g->attackProgress() < g->currentAttack()->hitTo + 0.02f) e.frame(frame, in);
    in.dodgePressed = true;
    e.frame(frame, in);
    CHECK(g->rolling() && !g->attacking());              // after the blade has passed: yes
    // An attack pressed mid-roll comes straight out of it.
    run(4);
    in.attackPressed = true;
    e.frame(frame, in);
    run(24);
    CHECK(!g->rolling());
    bool attackedAfter = g->attacking() || g->animation().rfind("light", 0) == 0;
    CHECK(attackedAfter);
    run(60);

    // Jumping plays take-off, then falling, then the landing.
    in.jumpPressed = true;
    in.jumpHeld = true;
    e.frame(frame, in);
    run(4);
    CHECK(g->animation() == "jump");
    in.jumpHeld = false;
    bool fell = false, landed = false;
    for (int i = 0; i < 120 && !landed; ++i) {
        e.frame(frame, in);
        if (g->animation() == "fall") fell = true;
        if (fell && g->animation() == "land") landed = true;
    }
    CHECK(fell && landed);

    // Dying: back at the start with full health after a moment.
    run(60);
    g->health = 5;
    d.alive = true;
    d.hp = d.maxHp;
    d.stun = d.cooldown = 0;
    d.pos = g->player.pos + Vec3(0, 0.2f, 0.5f);
    e.frame(frame, in);
    CHECK(g->dead() && approx(g->health, 0));
    d.alive = false;
    run(static_cast<int>(g->tuning.respawnDelay * 60) + 10);
    CHECK(!g->dead() && approx(g->health, g->maxHealth));
    CHECK(length(g->player.pos - Vec3(0, 1.5f, 10)) < 1.5f);   // the level's spawn point

    // God mode (F2) for testing damage output.
    in.godPressed = true;
    e.frame(frame, in);
    CHECK(g->godMode);
    run(100);
    d.alive = true;
    d.stun = d.cooldown = 0;
    d.pos = g->player.pos;
    run(5);
    CHECK(approx(g->health, g->maxHealth));

    // Grim's hits: heavier attacks show bigger numbers; demons of every kind die.
    for (int i = 0; i < 60; ++i) { d.pos = g->player.pos + Vec3(0, 0, 1.8f); d.stun = 1; e.frame(frame, in); }
    g->player.facing = 0;
    int hpBefore = d.hp;
    g->damageNumbers.clear();
    in.heavyPressed = true;
    e.frame(frame, in);
    while (g->attacking()) { d.pos = g->player.pos + Vec3(0, 0, 1.8f); d.push = Vec3(); e.frame(frame, in); }
    CHECK(d.hp == hpBefore - 2);
    bool two = false;
    for (const auto& n : g->damageNumbers) if (n.text == "2") two = true;
    CHECK(two);

    NullRenderer r;
    e.draw(r);
    CHECK(r.rects > 2 && r.finite);                      // health bar and demon bar drawn
}

static void testReloadKeepsModels() {
    // Saving a data file reloads everything. Models whose files did not change
    // must not be uploaded to the graphics card again (that piled up copies).
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    for (int i = 0; i < 10; ++i) e.frame(1.0f / 60.0f, in);
    NullRenderer r;
    e.draw(r);
    int uploads = r.meshes;
    CHECK(uploads > 29 + 45);
    for (int k = 0; k < 3; ++k) {
        CHECK(g->reload());
        e.frame(1.0f / 60.0f, in);
        e.draw(r);
    }
    CHECK(r.meshes == uploads);
}

static void testSoulBat() {
    // Its model: every piece on a bone, glowing eyes, the painted crimson wings.
    std::string err;
    RigModel bat;
    CHECK(bat.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_bat/soul_bat.txt", &err));
    CHECK(bat.meshes().size() == 22);   // each wing: arm, wrist and four fingers; each foot: ankle and toes
    bool glow = false, crimson = false;
    for (const auto& m : bat.meshes()) {
        CHECK(bat.rig.findPart(m.name) >= 0);
        for (size_t i = 0; i < m.colors.size(); i += 4) {
            if (m.colors[i + 3] == 250) glow = true;
            if (m.name.find("finger") != std::string::npos && m.colors[i] > 200 && m.colors[i + 1] < 90) crimson = true;
        }
    }
    CHECK(glow && crimson);
    for (const char* a : {"fly", "windup", "lunge", "hurt"}) CHECK(bat.rig.findAnim(a) >= 0);
    CHECK(bat.rig.findPart("bat_bite") >= 0);
    for (const char* b : {"bat_finger1.L", "bat_finger4.R", "bat_wing_hand.L", "bat_toes.L", "bat_toes.R"}) CHECK(bat.rig.findPart(b) >= 0);
    {
        // In flight its fingers fold like a fan on the up stroke and spread
        // on the down stroke: the outer finger's tip is well lower (folded
        // towards the body) half way up than half way down.
        Animator a;
        a.setRig(&bat.rig);
        a.play("fly");
        int tip = bat.rig.findPart("bat_finger1.L");
        const auto& clip = bat.rig.anims[static_cast<size_t>(bat.rig.findAnim("fly"))];
        auto tipY = [&](float t) {
            a.play("fly", true);
            a.update(t);
            std::vector<Mat4> mats;
            a.matrices(Mat4::identity(), mats);
            return mats[static_cast<size_t>(tip)].transformPoint(Vec3(0.5f, 0, 0)).y - mats[static_cast<size_t>(tip)].m[13];
        };
        CHECK(tipY(clip.duration * 0.2f) > tipY(clip.duration * 0.7f) + 0.05f);
    }

    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    int type = g->demonTypeIndex("soul_bat");
    CHECK(type >= 0 && g->demonTypes[type].swoop && g->demonTypes[type].health == 2);
    for (auto& d : g->demons) d.alive = false;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    run(60);
    float facing = g->player.facing;
    Vec3 ahead(std::sin(facing), 0, std::cos(facing));
    auto& d = g->demons[0];
    CHECK(d.type == type);
    auto hold = [&](float dist) {   // a bat held still in front of Grim
        d.alive = true;
        d.hp = d.maxHp;
        d.stun = 10;
        d.push = Vec3();
        d.pos = d.home = g->player.pos + ahead * dist + Vec3(0, 0.4f, 0);
    };

    // Two light hits kill it...
    g->godMode = true;
    hold(1.8f);
    in.attackPressed = true;
    e.frame(frame, in);
    in.attackPressed = false;
    run(20);
    CHECK(d.alive && d.hp == 1);
    d.pos = g->player.pos + ahead * 1.8f + Vec3(0, 0.4f, 0);   // undo its knock back
    d.stun = 10;
    d.push = Vec3();
    in.attackPressed = true;
    e.frame(frame, in);
    in.attackPressed = false;
    run(40);
    CHECK(!d.alive);
    run(60);
    // ...and so does one heavy.
    hold(1.8f);
    in.heavyPressed = true;
    e.frame(frame, in);
    in.heavyPressed = false;
    run(50);
    CHECK(!d.alive);
    run(60);

    // Only its bite hurts: hovering right against Grim does not.
    g->godMode = false;
    g->health = g->maxHealth;
    hold(0.4f);
    d.stun = 0;
    d.cooldown = 5;                      // not ready to attack yet
    run(30);
    CHECK(approx(g->health, g->maxHealth));

    // Hitting it during its warning breaks off the lunge. (Bats do not attack
    // while Grim cannot be hurt, so god mode stays off here.)
    g->godMode = false;
    g->health = g->maxHealth;
    hold(2.0f);
    d.stun = 0;
    d.cooldown = 0;
    d.hp = d.maxHp = 3;                  // tougher for this check, so one hit does not kill it
    int frames = 0;
    while (d.anim.current() != "windup" && frames++ < 400) e.frame(frame, in);
    CHECK(d.anim.current() == "windup");
    g->player.facing = std::atan2(d.pos.x - g->player.pos.x, d.pos.z - g->player.pos.z);
    bool lunged = false;
    in.heavyPressed = true;
    for (int i = 0; i < 40; ++i) {
        e.frame(frame, in);
        in.heavyPressed = false;
        if (d.anim.current() == "lunge") lunged = true;
    }
    CHECK(d.hp < 3 && !lunged);
}

static void testSoulHound() {
    // Its model: every piece on a bone, glowing fissures, a bite socket.
    std::string err;
    RigModel hound;
    CHECK(hound.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_hound/soul_hound.txt", &err));
    bool glow = false;
    for (const auto& m : hound.meshes()) {
        CHECK(hound.rig.findPart(m.name) >= 0);
        for (size_t i = 0; i < m.colors.size(); i += 4) if (m.colors[i + 3] == 250) glow = true;
    }
    CHECK(glow);
    for (const char* a : {"idle", "run", "windup", "lunge", "hurt"}) CHECK(hound.rig.findAnim(a) >= 0);
    CHECK(hound.rig.findPart("hound_bite") >= 0);

    // The refined skeleton (both hounds): hips (body), chest, neck, brows,
    // tongue, a tail in three, and each leg's wrist or hock and toes; the
    // one-piece torso and tail are cut into a mesh on each of those bones.
    {
        RigModel red;
        CHECK(red.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_hound_red/soul_hound_red.txt", &err));
        for (RigModel* m : {&hound, &red}) {
            CHECK(m->meshes().size() == 31);
            for (const char* b : {"hound_chest", "hound_neck", "hound_brow.L", "hound_tongue", "hound_tail2", "hound_tail3",
                                  "hound_fore_wrist.L", "hound_fore_toes.R", "hound_hind_hock.R", "hound_hind_toes.L"}) {
                bool meshed = false;
                for (const auto& mm : m->meshes()) if (mm.name == b) meshed = true;
                CHECK(m->rig.findPart(b) >= 0 && meshed);
            }
        }
        CHECK(red.rig.findPart("hound_muzzle") >= 0);
        auto pivotAt = [&](RigModel& m, const char* anim, float t, const char* bone) {
            Animator a;
            a.blendTime = 0;
            a.setRig(&m.rig);
            a.play(anim);
            a.update(0);
            for (float c = 0; c + 1.0f / 240.0f <= t; c += 1.0f / 240.0f) a.update(1.0f / 240.0f);
            std::vector<Mat4> mats;
            a.matrices(Mat4::identity(), mats);
            const Mat4& w = mats[static_cast<size_t>(m.rig.findPart(bone))];
            return Vec3(w.m[12], w.m[13], w.m[14]);
        };
        // Its paws stay on the ground when it crouches to pounce and when it
        // braces to spit (they used to sink in, and lift off).
        for (const char* b : {"hound_fore_paw.L", "hound_fore_paw.R", "hound_hind_paw.L", "hound_hind_paw.R"}) {
            float crouch = pivotAt(hound, "windup", 0.5f, b).y, braced = pivotAt(red, "aim", 0.4f, b).y;
            CHECK(crouch > 0.03f && crouch < 0.13f);
            CHECK(braced > 0.03f && braced < 0.13f);
        }
        // In the gallop each paw is lifted well clear as it swings forward and
        // flat on the ground (not through it) while it is down.
        const float stride = hound.rig.anims[static_cast<size_t>(hound.rig.findAnim("run"))].duration;
        const float groundFore = pivotAt(hound, "idle", 0, "hound_fore_paw.L").y;
        const float groundHind = pivotAt(hound, "idle", 0, "hound_hind_paw.L").y;
        CHECK(pivotAt(hound, "run", 0.0f, "hound_fore_paw.L").y > groundFore + 0.2f);
        CHECK(std::fabs(pivotAt(hound, "run", stride * 0.5f, "hound_fore_paw.L").y - groundFore) < 0.02f);
        CHECK(pivotAt(hound, "run", stride * 0.5f, "hound_hind_paw.L").y > groundHind + 0.15f);
        CHECK(std::fabs(pivotAt(hound, "run", 0.0f, "hound_hind_paw.L").y - groundHind) < 0.02f);
        for (int k = 0; k < 12; ++k)
            for (const char* b : {"hound_fore_paw.L", "hound_fore_paw.R", "hound_hind_paw.L", "hound_hind_paw.R"})
                CHECK(pivotAt(hound, "run", stride * k / 12.0f, b).y > groundHind - 0.02f);
    }

    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    int type = g->demonTypeIndex("soul_hound");
    int batType = g->demonTypeIndex("soul_bat");
    CHECK(type >= 0 && g->demonTypes[type].swoop && g->demonTypes[type].ground && g->demonTypes[type].health == 3);
    CHECK(g->demonTypes[type].damage > g->demonTypes[batType].damage);   // it hits harder than a bat
    for (auto& d : g->demons) d.alive = false;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    run(60);
    float facing = g->player.facing;
    Vec3 ahead(std::sin(facing), 0, std::cos(facing));
    int hi = -1, bi = -1;
    for (size_t k = 0; k < g->demons.size(); ++k) {
        if (g->demons[k].type == type && hi < 0) hi = static_cast<int>(k);
        if (g->demons[k].type == batType && bi < 0) bi = static_cast<int>(k);
    }
    CHECK(hi >= 0 && bi >= 0);
    auto& d = g->demons[hi];
    const float standY = g->demonTypes[type].middle * g->demonTypes[type].size;   // its middle above flat ground
    auto place = [&](float dist) {
        d.pos = g->player.pos + ahead * dist;
        d.pos.y = standY;
        d.stun = 10;
        d.push = Vec3();
    };
    auto hold = [&](float dist) { d.alive = true; d.hp = d.maxHp; place(dist); };

    // Three light hits kill it; two do not.
    g->godMode = true;
    hold(1.8f);
    for (int hit = 0; hit < 3; ++hit) {
        CHECK(d.alive);
        place(1.8f);                     // undo its knock back
        in.attackPressed = true;
        e.frame(frame, in);
        in.attackPressed = false;
        run(hit < 2 ? 25 : 40);
        if (hit < 2) CHECK(d.alive && d.hp == 2 - hit);
    }
    CHECK(!d.alive);
    run(60);
    // Two heavy hits kill it; one does not.
    hold(1.8f);
    in.heavyPressed = true;
    e.frame(frame, in);
    in.heavyPressed = false;
    run(50);
    CHECK(d.alive);
    place(1.8f);
    in.heavyPressed = true;
    e.frame(frame, in);
    in.heavyPressed = false;
    run(50);
    CHECK(!d.alive);
    run(60);

    // It stays on the ground while it chases, crouches and pounces, and its
    // bite costs Grim its damage.
    g->godMode = false;
    g->health = g->maxHealth = 1000;
    hold(5.0f);
    d.stun = 0;
    d.cooldown = 0;
    float lowest = 1e9f, highest = -1e9f;
    bool pounced = false;
    for (int i = 0; i < 400 && approx(g->health, g->maxHealth); ++i) {
        e.frame(frame, in);
        lowest = std::fmin(lowest, d.pos.y);
        highest = std::fmax(highest, d.pos.y);
        if (d.anim.current() == "lunge") pounced = true;
    }
    CHECK(pounced);
    CHECK(lowest > standY - 0.05f && highest < standY + 0.5f);   // no higher than its hop
    CHECK(approx(g->maxHealth - g->health, g->demonTypes[type].damage));

    // A bat right overhead does not push it aside: it runs under bats.
    for (auto& o : g->demons) o.alive = false;
    auto& b = g->demons[bi];
    Vec3 far = g->player.pos + Vec3(std::cos(facing), 0, -std::sin(facing)) * 40.0f;   // well out of sight
    d.alive = b.alive = true;
    d.hp = d.maxHp;
    b.hp = b.maxHp;
    d.stun = b.stun = 0;
    d.home = d.pos = Vec3(far.x, standY, far.z);
    b.home = b.pos = Vec3(far.x + 0.15f, standY + 0.5f, far.z);   // almost straight above
    d.engaged = b.engaged = -1;
    d.mode = b.mode = ReaperScene::Demon::Mode::Chase;   // fresh, not still backing off from its bite
    d.modeTimer = b.modeTimer = 0;
    run(60);
    float dx = d.pos.x - b.pos.x, dz = d.pos.z - b.pos.z;
    CHECK(std::sqrt(dx * dx + dz * dz) < 0.25f);
}

static void testSolids() {
    // A 2 m square block, 1 m tall, and a ring (a square with a square hole).
    auto square = [](float c, float h) {
        std::vector<Solid::Edge> e = {{-h + c, -h + c, h + c, -h + c}, {h + c, -h + c, h + c, h + c},
                                      {h + c, h + c, -h + c, h + c}, {-h + c, h + c, -h + c, -h + c}};
        return e;
    };
    Solid block;
    block.ymin = 0;
    block.ymax = 1;
    block.edges = square(0, 1);
    block.finish();
    CHECK(block.inside(0.5f, 0.5f) && !block.inside(1.5f, 0));
    float nx, nz;
    CHECK(approx(block.nearest(2, 0, nx, nz), 1.0f) && approx(nx, 1.0f));
    CHECK(block.touches(1.3f, 0, 0.4f) && !block.touches(1.5f, 0, 0.4f));
    Solid ring;
    ring.ymin = 0;
    ring.ymax = 3;
    ring.edges = square(0, 5);
    for (const auto& e : square(0, 4)) ring.edges.push_back(e);
    ring.finish();
    CHECK(!ring.inside(0, 0) && ring.inside(4.5f, 0) && !ring.inside(6, 0));   // the hole is not solid

    CollisionWorld w;
    w.solids = {block, ring};
    // Sliding into the block's side stops at it; landing on it stands on top.
    Vec3 p(-3, 0.5f, 0), half(0.4f, 0.5f, 0.4f);
    MoveResult m = w.moveBox(p, half, Vec3(2.5f, 0, 0));
    CHECK(m.hitWall && approx(p.x, -1.4f));
    p = Vec3(0.2f, 3, 0.2f);
    m = w.moveBox(p, half, Vec3(0, -3, 0));
    CHECK(m.hitGround && approx(p.y, 1.5f));
    float gy = 0;
    CHECK(w.groundBelow(Vec3(0.9f, 1.5f, 0), half, gy) && approx(gy, 1.0f));   // still on it at the edge
    // Running at the ring from inside stops inside it; it can be cleared by a jump.
    p = Vec3(2, 0.5f, 0);
    w.moveBox(p, half, Vec3(5, 0, 0));
    CHECK(approx(p.x, 3.6f));
    p = Vec3(2, 4, 0);
    CHECK(!w.moveBox(p, half, Vec3(5, 0, 0)).hitWall && approx(p.x, 7.0f));
    // Lines through walls.
    CHECK(w.solidAt(Vec3(4.5f, 1, 0)) && !w.solidAt(Vec3(4.5f, 3.5f, 0)));
    CHECK(w.clearTo(Vec3(2, 1, 0), Vec3(6, 1, 0)) < 0.55f && approx(w.clearTo(Vec3(2, 1, 0), Vec3(3.5f, 1, 0)), 1.0f));
}

static void testTheCell() {
    // The training arena, reached through the hub's portal.
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "the_cell.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    if (!g->error().empty()) std::printf("  %s\n", g->error().c_str());
    CHECK(g->levelFile() == "the_cell.txt");
    CHECK(g->world.solids.size() == 30 && g->world.boxes.size() == 1);   // and the horde altar
    // No enemies wait in the arena: they come only when Grim uses the altar
    // (testHorde).
    CHECK(g->demons.empty() && g->demonsAlive() == 0 && g->hasAltar());

    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    // Grim starts on player_start, facing the middle, standing on the floor.
    run(60);
    CHECK(g->player.grounded && approx(g->player.pos.y, g->player.half.y) && approx(g->player.pos.z, 19.0f));
    CHECK(std::fabs(wrapAngle(g->player.facing - PI)) < 0.01f);
    // Running north from the middle at the wall (clear of crates, and not the
    // gate behind him, which is the way back to the hub): the wall stops him.
    g->player.teleport(Vec3(3, 1, 0));
    run(20);
    in.moveY = 1;
    run(300);
    in.moveY = 0;
    CHECK(g->levelFile() == "the_cell.txt");
    float out = length(Vec3(g->player.pos.x, 0, g->player.pos.z));
    CHECK(out > 34.5f && out < 36.0f && g->player.grounded);
    // ...and the camera stays on his side of it.
    // ...and a line from him through the wall (where a camera would be if he
    // had his back to it) is blocked, so the camera comes in in front of it.
    Vec3 head = g->player.pos + Vec3(0, 0.6f, 0);
    CHECK(g->world.clearTo(head, head + Vec3(0, 3, -9)) < 0.3f);
    CHECK(approx(g->world.clearTo(Vec3(0, 1.5f, 10), Vec3(0, 4.5f, 19)), 1.0f));   // open floor
    // Dropped onto one of the crates (about 1 m tall), he stands on top.
    const Solid* crate = nullptr;
    for (const auto& s : g->world.solids) if (s.ymax > 0.8f && s.ymax < 1.3f) { crate = &s; break; }
    CHECK(crate != nullptr);
    if (crate) {
        float cx = 0.5f * (crate->minX + crate->maxX), cz = 0.5f * (crate->minZ + crate->maxZ);
        g->player.teleport(Vec3(cx, crate->ymax + 2.5f, cz));
        run(90);
        CHECK(g->player.grounded && approx(g->player.pos.y, crate->ymax + g->player.half.y));
    }
    // Left alone a while, the arena stays empty.
    run(600);
    CHECK(g->demons.empty() && !g->hordeRunning());
}

static void testHorde() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "the_cell.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    CHECK(g->error().empty());
    CHECK(g->hasAltar() && g->hordeRules.rounds == 100 && g->hordeRules.checkpoint == 10);
    int bat = g->demonTypeIndex("soul_bat"), boss = g->demonTypeIndex("soul_bear_red");
    auto countOf = [](const std::vector<int>& v, int t) { return static_cast<int>(std::count(v.begin(), v.end(), t)); };
    auto bosses = [&](int round) {
        int n = 0;
        for (const auto& w : g->hordeRoundEntries(round)) if (w.boss) { ++n; CHECK(w.type == boss); }
        return n;
    };
    CHECK(g->hordeRoundTypes(1).size() == 3 && countOf(g->hordeRoundTypes(1), bat) == 3);
    // The boss is the red Soul Bear, on every 10th round (one more every
    // three boss rounds); it also comes as an ordinary enemy from round 22.
    CHECK(bosses(9) == 0 && bosses(10) == 1 && bosses(40) == 2);
    CHECK(countOf(g->hordeRoundTypes(10), boss) == 1 && countOf(g->hordeRoundTypes(21), boss) == 0 &&
          countOf(g->hordeRoundTypes(22), boss) == 1);
    CHECK(g->hordeRoundTypes(100).size() > g->hordeRoundTypes(50).size());
    // No stand-ins in any round.
    for (int round = 1; round <= 100; ++round)
        for (int t : g->hordeRoundTypes(round)) CHECK(!g->demonTypes[static_cast<size_t>(t)].model.empty());
    CHECK(g->demons.empty());   // the arena is empty before the altar

    // Using the altar from where Grim starts does nothing: he must be at it.
    run(30);
    in.interactPressed = true;
    run(1);
    in.interactPressed = false;
    CHECK(!g->hordeRunning());
    g->godMode = true;
    g->player.teleport(Vec3(0, 1, 2.0f));
    run(30);
    CHECK(g->nearAltar());
    in.interactPressed = true;
    run(1);
    in.interactPressed = false;
    CHECK(g->hordeState() == ReaperScene::HordeState::Break && g->hordeRound() == 1);
    CHECK(g->demonsAlive() == 0);

    // Round 1: three Soul Bats come in at the edge and hunt Grim down.
    run(static_cast<int>(g->hordeRules.firstBreak * 60) + 60);
    CHECK(g->hordeState() == ReaperScene::HordeState::Fighting);
    std::vector<const ReaperScene::Demon*> horde;
    for (const auto& d : g->demons) if (d.horde && d.alive) horde.push_back(&d);
    CHECK(horde.size() == 3 && g->hordeLeft() == 3);
    float before = 0;
    for (auto* d : horde) {
        CHECK(d->type == bat && d->hunt);
        before += length(d->pos - g->player.pos);
    }
    run(60);
    float after = 0;
    for (const auto& d : g->demons) if (d.horde && d.alive) after += length(d.pos - g->player.pos);
    CHECK(after < before - 5.0f);   // all coming for him from across the arena

    // Beat rounds (here simply by taking the enemies out) up to round 10:
    // then the game waits for the choice.
    auto clearRounds = [&](int until) {
        for (int i = 0; i < 60 * 600 && !(g->hordeState() == ReaperScene::HordeState::Choice) && g->hordeRunning() &&
                        g->hordeRound() <= until; ++i) {
            for (auto& d : g->demons) if (d.horde) d.alive = false;
            e.frame(frame, in);
        }
    };
    clearRounds(10);
    CHECK(g->hordeState() == ReaperScene::HordeState::Choice && g->hordeRound() == 10);
    CHECK(g->hordeBest() == 10 && g->demons.empty());   // the beaten ones are gone
    Vec3 at = g->player.pos;
    in.moveY = 1;
    run(60);
    in.moveY = 0;
    CHECK(approx(length(g->player.pos - at), 0.0f));   // paused
    in.jumpPressed = true;                              // A: keep going
    run(1);
    CHECK(g->hordeState() == ReaperScene::HordeState::Break && g->hordeRound() == 11);
    // Ground enemies that come in stand on the arena floor: wait for a
    // Soul Hound in round 11 (they come from round 3).
    {
        int hound = g->demonTypeIndex("soul_hound");
        bool stood = false;
        for (int i = 0; i < 60 * 60 && !stood; ++i) {
            e.frame(frame, in);
            for (const auto& d : g->demons)
                if (d.horde && d.alive && d.type == hound && d.stun <= 0) {
                    const auto& t = g->demonTypes[static_cast<size_t>(hound)];
                    if (approx(d.pos.y, t.middle * t.size, 0.02f)) stood = true;
                }
        }
        CHECK(stood);
    }
    // A boss round has the red Soul Bear as its boss, boss_health times as
    // tough as an ordinary one that round.
    clearRounds(19);
    run(static_cast<int>(g->hordeRules.breakTime * 60) + 30);
    CHECK(g->hordeRound() == 20);
    bool bigOne = false;
    for (int i = 0; i < 60 * 60 && !bigOne; ++i) {   // wait for it to come in (beating the rest, to make room)
        for (auto& d : g->demons) {
            if (d.horde && d.type == boss)
                bigOne = d.maxHp > g->demonTypes[boss].health * 3 && d.damageScale > 1.1f && d.souls == 8;
            else if (d.horde) d.alive = false;
        }
        e.frame(frame, in);
    }
    CHECK(bigOne && approx(g->hordeRules.bossHealth, 3.0f));
    clearRounds(20);
    CHECK(g->hordeState() == ReaperScene::HordeState::Choice && g->hordeRound() == 20);
    in.dodgePressed = true;                             // B: end it
    run(1);
    CHECK(!g->hordeRunning() && g->demonsAlive() == 0);   // the arena is empty again
    CHECK(g->hordeMessage().find("after round 20") != std::string::npos);

    // Falling ends it.
    g->player.teleport(Vec3(0, 1, 2.0f));
    run(10);
    in.interactPressed = true;
    run(1);
    in.interactPressed = false;
    CHECK(g->hordeRunning());
    g->godMode = false;
    run(10);
    g->hurtGrim(100000, g->player.pos + Vec3(1, 0, 0));
    run(30);   // past the freeze-frame of the hit
    CHECK(!g->hordeRunning() && g->hordeMessage().find("fell on round 1") != std::string::npos);
    run(200);   // back on his feet

    // Beating the last round wins it.
    g->godMode = true;
    g->hordeRules.rounds = 2;
    g->player.teleport(Vec3(0, 1, 2.0f));
    run(10);
    in.interactPressed = true;
    run(1);
    in.interactPressed = false;
    clearRounds(3);
    CHECK(!g->hordeRunning() && g->hordeMessage().find("beaten") != std::string::npos);
    CHECK(g->demonsAlive() == 0);
}

static void testRedHound() {
    // Its model: a muzzle for its fireballs, and aim and spit as well as the
    // Soul Hound's moves; its fireball is its own model.
    std::string err;
    RigModel red;
    CHECK(red.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_hound_red/soul_hound_red.txt", &err));
    for (const char* a : {"idle", "run", "aim", "spit", "hurt"}) CHECK(red.rig.findAnim(a) >= 0);
    CHECK(red.rig.findPart("hound_muzzle") >= 0);

    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    int type = g->demonTypeIndex("soul_hound_red");
    CHECK(type >= 0);
    const auto& t = g->demonTypes[type];
    CHECK(t.ranged && t.ground && t.health == 3 && !t.projectile.empty());
    for (auto& d : g->demons) d.alive = false;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    run(60);
    // One on the open ground in front of Grim (the level has none, so borrow
    // a demon slot for it).
    auto& d = g->demons[0];
    d.type = type;
    d.anim.setRig(&g->typeModel(type).rig);
    d.maxHp = d.hp = t.health;
    d.alive = true;
    d.stun = d.cooldown = 0;
    float f = g->player.facing;
    Vec3 ahead(std::sin(f), 0, std::cos(f));
    const float standY = t.middle * t.size;
    d.pos = d.home = d.prevPos = g->player.pos + ahead * 6.0f;
    d.pos.y = d.home.y = standY;
    g->health = g->maxHealth = 1000;
    bool aimed = false, spat = false, hit = false;
    float lowest = 1e9f, highest = -1e9f, shotY = 0;
    for (int i = 0; i < 60 * 8 && !hit; ++i) {
        g->player.teleport(g->player.pos);   // Grim stands still
        e.frame(frame, in);
        lowest = std::fmin(lowest, d.pos.y);
        highest = std::fmax(highest, d.pos.y);
        if (d.anim.current() == "aim") aimed = true;
        if (d.anim.current() == "spit") spat = true;
        if (!g->enemyShots.empty() && shotY == 0) shotY = g->enemyShots[0].pos.y;
        if (g->health < g->maxHealth) hit = true;
    }
    CHECK(aimed && spat && hit);
    CHECK(approx(g->maxHealth - g->health, t.damage));      // a fireball, for its damage
    CHECK(lowest > standY - 0.05f && highest < standY + 0.05f);   // feet on the ground throughout
    CHECK(shotY > 0.3f && shotY < 1.5f);                     // from its mouth, low down
    Vec3 flat(d.pos.x - g->player.pos.x, 0, d.pos.z - g->player.pos.z);
    CHECK(length(flat) > t.keep - 2.0f);                     // it backed off to shoot from range
}

static void testGoblins() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    // The hounds bite from their jaws (the socket names carry the model's prefix).
    {
        int hound = g->demonTypeIndex("soul_hound");
        auto& d = g->demons[0];
        d.type = hound;
        d.anim.setRig(&g->typeModel(hound).rig);
        d.anim.play("idle");
        Vec3 bite = g->demonBitePoint(d);
        CHECK(length(bite - d.pos) > 0.3f);
    }
    struct Want { const char* name; int health; float damage; } wants[] = {{"soul_goblin", 15, 5}, {"soul_hobgoblin", 30, 10}};
    for (const Want& w : wants) {
        int type = g->demonTypeIndex(w.name);
        CHECK(type >= 0);
        if (type < 0) continue;
        const auto& t = g->demonTypes[type];
        CHECK(t.health == w.health && approx(t.damage, w.damage) && t.swoop && t.ground);
        const RigModel& m = g->typeModel(type);
        for (const char* a : {"idle", "run", "windup", "lunge", "hurt"}) CHECK(m.rig.findAnim(a) >= 0);
        for (auto& d : g->demons) d.alive = false;
        run(30);
        auto& d = g->demons[0];
        d.type = type;
        d.anim.setRig(&m.rig);
        d.anim.play("idle");
        d.maxHp = d.hp = t.health;
        d.alive = true;
        d.stun = d.cooldown = 0;
        d.mode = ReaperScene::Demon::Mode::Chase;
        d.engaged = -1;
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f));
        const float standY = t.middle * t.size;
        d.pos = d.home = d.prevPos = g->player.pos + ahead * 5.0f;
        d.pos.y = d.home.y = standY;
        CHECK(length(g->demonBitePoint(d) - d.pos) > 0.3f * t.size);   // it strikes with its claws
        g->godMode = false;
        g->health = g->maxHealth = 1000;
        float lowest = 1e9f, highest = -1e9f;
        bool struck = false;
        for (int i = 0; i < 60 * 8 && approx(g->health, g->maxHealth); ++i) {
            g->player.teleport(g->player.pos);
            e.frame(frame, in);
            lowest = std::fmin(lowest, d.pos.y);
            highest = std::fmax(highest, d.pos.y);
            if (d.anim.current() == "lunge") struck = true;
        }
        CHECK(struck && approx(g->maxHealth - g->health, w.damage));
        CHECK(lowest > standY - 0.05f && highest < standY + t.hop + 0.05f);
        // A light hit takes one of its many points of health.
        g->godMode = true;
        run(120);
        d.pos = g->player.pos + ahead * 1.8f;
        d.pos.y = standY;
        d.stun = 10;
        d.hp = d.maxHp;
        g->player.facing = f;
        in.attackPressed = true;
        e.frame(frame, in);
        in.attackPressed = false;
        run(25);
        CHECK(d.alive && d.hp == w.health - 1);
    }
}

static void testRedGoblins() {
    // The fire-throwing goblins: ranged, on the ground, throwing from the
    // left palm for their damage.
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    struct Want { const char* name; int health; float damage; } wants[] = {{"soul_goblin_red", 15, 5}, {"soul_hobgoblin_red", 30, 10}};
    for (const Want& w : wants) {
        int type = g->demonTypeIndex(w.name);
        CHECK(type >= 0);
        if (type < 0) continue;
        const auto& t = g->demonTypes[type];
        CHECK(t.health == w.health && approx(t.damage, w.damage) && t.ranged && t.ground && !t.projectile.empty());
        const RigModel& m = g->typeModel(type);
        for (const char* a : {"idle", "run", "aim", "spit", "hurt"}) CHECK(m.rig.findAnim(a) >= 0);
        for (auto& d : g->demons) d.alive = false;
        g->enemyShots.clear();
        run(30);
        auto& d = g->demons[0];
        d.type = type;
        d.anim.setRig(&m.rig);
        d.anim.play("idle");
        d.maxHp = d.hp = t.health;
        d.alive = true;
        d.stun = d.cooldown = 0;
        d.mode = ReaperScene::Demon::Mode::Chase;
        d.engaged = -1;
        float f = g->player.facing;
        Vec3 ahead(std::sin(f), 0, std::cos(f));
        const float standY = t.middle * t.size;
        d.pos = d.home = d.prevPos = g->player.pos + ahead * (t.keep - 0.5f);
        d.pos.y = d.home.y = standY;
        g->godMode = false;
        g->health = g->maxHealth = 1000;
        Vec3 from;
        bool aimed = false, threw = false;
        float lowest = 1e9f, highest = -1e9f;
        for (int i = 0; i < 60 * 10 && approx(g->health, g->maxHealth); ++i) {
            g->player.teleport(g->player.pos);
            size_t before = g->enemyShots.size();
            Vec3 at = d.pos;
            e.frame(frame, in);
            lowest = std::fmin(lowest, d.pos.y);
            highest = std::fmax(highest, d.pos.y);
            if (d.anim.current() == "aim") aimed = true;
            if (g->enemyShots.size() > before && !threw) {
                threw = true;
                from = g->enemyShots.back().pos - at;
            }
        }
        CHECK(aimed && threw && approx(g->maxHealth - g->health, w.damage));
        CHECK(length(Vec3(from.x, 0, from.z)) > 0.2f * t.size);      // from its hand, not its middle
        CHECK(lowest > standY - 0.05f && highest < standY + 0.05f);  // feet on the ground
        g->godMode = true;
        g->enemyShots.clear();
        run(120);
    }
}

static void testBungalow() {
    // The game starts in the hub (tuning.txt: level deaths_bungalow.txt).
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    CHECK(g->error().empty());
    if (!g->error().empty()) std::printf("  %s\n", g->error().c_str());
    CHECK(g->levelFile() == "deaths_bungalow.txt" && !g->world.ground.empty() && g->demons.empty());
    // Grim lands on the island where he starts, on hub_arrival.
    run(90);
    float gy = 0;
    CHECK(g->player.grounded && g->world.groundBelow(g->player.pos, g->player.half, gy));
    CHECK(approx(g->player.pos.y, gy + g->player.half.y));
    // Running about for a while (round and round, every way): he stays on his
    // feet on the island, never off it, in a wall or under the floor.
    bool ok = true;
    for (int i = 0; i < 60 * 20; ++i) {
        float a = static_cast<float>(i) * 0.004f;
        in.moveX = std::sin(a * 3.0f);
        in.moveY = std::cos(a * 2.0f);
        e.frame(frame, in);
        float y;
        if (!g->world.ground.floorAt(g->player.pos.x, g->player.pos.z, y) || g->player.pos.y - g->player.half.y < y - 0.05f ||
            g->world.ground.blockedAt(g->player.pos.x, g->player.pos.z))
            ok = false;
    }
    in.moveX = in.moveY = 0;
    CHECK(ok && g->levelFile() == "deaths_bungalow.txt");
    // He walks up the steps onto the bungalow's deck (higher than a step
    // from the sand, so only up its stairs).
    float sand = 0, deck = 0;
    CHECK(g->world.ground.floorAt(0, 0.5f, sand) && g->world.ground.floorAt(-2, -5, deck) && deck > sand + 0.3f);

    // The portal at the end of the dock takes him to The Cell, souls and all.
    g->soulsCollected = 7;
    g->player.teleport(Vec3(22, 1.9f, 19.8f));   // on the platform, between the dock's ropes
    g->player.facing = 0;
    g->camera.yaw = PI;      // looking along +z, at the portal
    run(20);
    in.moveY = 1;
    for (int i = 0; i < 60 * 4 && g->levelFile() != "the_cell.txt"; ++i) e.frame(frame, in);
    in.moveY = 0;
    run(60);
    CHECK(g->levelFile() == "the_cell.txt" && g->error().empty() && g->soulsCollected == 7);
    CHECK(length(Vec3(g->player.pos.x, 0, g->player.pos.z - 19)) < 1.0f);   // on player_start
    CHECK(!g->travelling());
    // The Cell's entry gate leads back, to the end of the dock.
    g->player.teleport(Vec3(0, 1, 33));
    g->camera.yaw = PI;
    run(10);
    in.moveY = 1;
    for (int i = 0; i < 60 * 4 && g->levelFile() != "deaths_bungalow.txt"; ++i) e.frame(frame, in);
    in.moveY = 0;
    run(60);
    CHECK(g->levelFile() == "deaths_bungalow.txt" && g->soulsCollected == 7);
    CHECK(length(Vec3(g->player.pos.x - 21.5f, 0, g->player.pos.z - 19.3f)) < 1.0f && g->player.grounded);
}

static void testSoulCats() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    int cat = g->demonTypeIndex("soul_cat"), red = g->demonTypeIndex("soul_cat_red"), bat = g->demonTypeIndex("soul_bat");
    CHECK(cat >= 0 && red >= 0);
    if (cat < 0 || red < 0) return;
    const auto& ct = g->demonTypes[cat];
    const auto& rt = g->demonTypes[red];
    CHECK(ct.behind && ct.sense > g->tuning.demonAggroRange && ct.sneak > 1 && rt.behind && rt.breath > 0);
    float f = g->player.facing;
    Vec3 ahead(std::sin(f), 0, std::cos(f)), side(ahead.z, 0, -ahead.x);
    auto place = [&](ReaperScene::Demon& d, int type, Vec3 at) {
        d.type = type;
        d.anim.setRig(&g->typeModel(type).rig);
        d.anim.play("idle");
        d.maxHp = d.hp = g->demonTypes[type].health;
        d.alive = true;
        d.stun = d.cooldown = d.breathing = 0;
        d.mode = ReaperScene::Demon::Mode::Chase;
        d.engaged = -1;
        const auto& t = g->demonTypes[type];
        d.pos = d.home = d.prevPos = at;
        d.pos.y = d.home.y = t.ground ? t.middle * t.size : at.y;
    };
    // The refined skeleton (both cats): hips, chest, neck, ears, brows,
    // tongue, a tail in four along its spiral, each leg's wrist or hock and
    // toes; and a stalk clip. Its paws stay planted where they should be, and
    // its ears lie flat when it crouches and stalks.
    {
        std::string err;
        RigModel cm, rm;
        CHECK(cm.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_cat/soul_cat.txt", &err));
        CHECK(rm.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_cat_red/soul_cat_red.txt", &err));
        for (RigModel* m : {&cm, &rm}) {
            CHECK(m->meshes().size() == 34);
            for (const char* b : {"cat_chest", "cat_neck", "cat_ear.L", "cat_ear.R", "cat_tongue", "cat_tail2", "cat_tail4",
                                  "cat_fore_wrist.R", "cat_fore_toes.L", "cat_hind_hock.L", "cat_hind_toes.R"}) {
                bool meshed = false;
                for (const auto& mm : m->meshes()) if (mm.name == b) meshed = true;
                CHECK(m->rig.findPart(b) >= 0 && meshed);
            }
            CHECK(m->rig.findAnim("sneak") >= 0);
        }
        CHECK(rm.rig.findPart("cat_muzzle") >= 0);
        auto pose = [&](RigModel& m, const char* anim, float t) {
            Animator a;
            a.blendTime = 0;
            a.setRig(&m.rig);
            a.play(anim);
            a.update(0);
            for (float c = 0; c + 1.0f / 240.0f <= t; c += 1.0f / 240.0f) a.update(1.0f / 240.0f);
            std::vector<Mat4> mats;
            a.matrices(Mat4::identity(), mats);
            return mats;
        };
        auto at = [&](RigModel& m, const std::vector<Mat4>& mats, const char* bone) {
            const Mat4& w = mats[static_cast<size_t>(m.rig.findPart(bone))];
            return Vec3(w.m[12], w.m[13], w.m[14]);
        };
        const char* paws[] = {"cat_fore_paw.L", "cat_fore_paw.R", "cat_hind_paw.L", "cat_hind_paw.R"};
        auto rest = pose(cm, "idle", 0);
        auto crouch = pose(cm, "windup", 0.5f), breath = pose(rm, "spit", 0.45f);
        for (const char* b : paws) {
            float y0 = at(cm, rest, b).y;
            CHECK(std::fabs(at(cm, crouch, b).y - y0) < 0.02f);
            CHECK(std::fabs(at(rm, breath, b).y - y0) < 0.02f);
        }
        // Stalking: belly low, and at every moment two paws (a diagonal pair)
        // are down on the ground.
        const float stalk = cm.rig.anims[static_cast<size_t>(cm.rig.findAnim("sneak"))].duration;
        for (int k = 0; k < 8; ++k) {
            auto m = pose(cm, "sneak", stalk * k / 8.0f);
            CHECK(at(cm, m, "cat_body").y < at(cm, rest, "cat_body").y - 0.1f);
            int down = 0;
            for (const char* b : paws) if (at(cm, m, b).y < at(cm, rest, b).y + 0.01f) ++down;
            CHECK(down >= 2);
        }
        // Ears: their tips are well lower laid flat (crouching) than up (idle).
        auto tip = [&](const std::vector<Mat4>& mats) {
            return mats[static_cast<size_t>(cm.rig.findPart("cat_ear.L"))].transformPoint(Vec3(0, 0.15f, 0)).y -
                   at(cm, mats, "cat_ear.L").y;
        };
        CHECK(tip(rest) > tip(crouch) + 0.03f);
    }

    for (auto& d : g->demons) d.alive = false;
    run(30);
    // Keen senses: a cat notices Grim 15 m off; a bat there does not.
    place(g->demons[0], cat, g->player.pos + ahead * 15.0f);
    place(g->demons[1], bat, g->player.pos + ahead * 15.0f + side * 3.0f + Vec3(0, 1.2f, 0));
    run(2);
    CHECK(g->demons[0].engaged >= 0 && g->demons[1].engaged < 0);
    g->demons[1].alive = false;

    // It sneaks round to his back before it strikes, keeping its distance
    // while it is in front of him, and pounces on his back for more.
    g->godMode = false;
    g->health = g->maxHealth = 1000;
    auto& d = g->demons[0];
    place(d, cat, g->player.pos + ahead * 8.0f);
    float closestInFront = 1e9f, behindAtStrike = 1;
    bool struck = false, slunk = false;
    for (int i = 0; i < 60 * 12 && approx(g->health, g->maxHealth); ++i) {
        g->player.teleport(g->player.pos);
        g->player.facing = f;
        e.frame(frame, in);
        Vec3 off(d.pos.x - g->player.pos.x, 0, d.pos.z - g->player.pos.z);
        float fwd = dot(off, ahead) / std::fmax(1e-3f, length(off));
        if (fwd > 0.3f) closestInFront = std::fmin(closestInFront, length(off));
        if (d.anim.current() == "sneak") slunk = true;   // it slinks while it goes round
        if (!struck && d.mode == ReaperScene::Demon::Mode::Windup) {
            struck = true;
            behindAtStrike = fwd;
        }
    }
    CHECK(struck && behindAtStrike < -0.6f);       // it was behind him when it crouched to pounce
    CHECK(slunk);
    CHECK(closestInFront > 4.0f);                   // and never came close in front of him
    CHECK(approx(g->maxHealth - g->health, ct.damage * ct.sneak));   // a sneak attack
    // If he keeps turning to face it, it never gets its chance.
    g->godMode = true;
    run(120);
    g->godMode = false;
    g->health = g->maxHealth;
    place(d, cat, g->player.pos + ahead * 8.0f);
    bool attacked = false;
    for (int i = 0; i < 60 * 8; ++i) {
        Vec3 to = d.pos - g->player.pos;
        g->player.teleport(g->player.pos);
        g->player.facing = std::atan2(to.x, to.z);
        e.frame(frame, in);
        if (d.mode == ReaperScene::Demon::Mode::Windup || d.mode == ReaperScene::Demon::Mode::Lunge) attacked = true;
    }
    CHECK(!attacked && approx(g->health, g->maxHealth));

    // The red one sneaks behind too, and breathes fire on his back.
    g->godMode = true;
    run(120);
    g->godMode = false;
    g->health = g->maxHealth;
    d.alive = false;
    auto& r = g->demons[1];
    place(r, red, g->player.pos + ahead * 7.0f);
    bool breathed = false;
    float behindAtBreath = 1;
    for (int i = 0; i < 60 * 12 && approx(g->health, g->maxHealth); ++i) {
        g->player.teleport(g->player.pos);
        g->player.facing = f;
        e.frame(frame, in);
        if (r.breathing > 0 && !breathed) {
            breathed = true;
            Vec3 off(r.pos.x - g->player.pos.x, 0, r.pos.z - g->player.pos.z);
            behindAtBreath = dot(off, ahead) / std::fmax(1e-3f, length(off));
        }
    }
    CHECK(breathed && behindAtBreath < -0.6f && r.anim.current() == "spit");
    CHECK(approx(g->maxHealth - g->health, rt.damage));
    g->godMode = true;
    run(120);
}

static void testSoulBears() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    int bear = g->demonTypeIndex("soul_bear"), red = g->demonTypeIndex("soul_bear_red");
    CHECK(bear >= 0 && red >= 0);
    if (bear < 0 || red < 0) return;
    const auto& bt = g->demonTypes[bear];
    const auto& rt = g->demonTypes[red];
    for (int type : {bear, red}) {
        const RigModel& m = g->typeModel(type);
        for (const char* a : {"idle", "run", "windup", "lunge", "slash_l", "slash_r", "hurt"}) CHECK(m.rig.findAnim(a) >= 0);
        for (const char* sk : {"bear_bite", "bear_claw_l", "bear_claw_r"}) CHECK(m.rig.findPart(sk) >= 0);
    }
    CHECK(g->typeModel(red).rig.findPart("bear_back_l") >= 0 && g->typeModel(red).rig.findPart("bear_back_r") >= 0);
    CHECK(rt.chargeShots == 2 && bt.chargeShots == 0 && bt.slashRange > 0);
    float f = g->player.facing;
    Vec3 ahead(std::sin(f), 0, std::cos(f));
    auto place = [&](ReaperScene::Demon& d, int type, float dist) {
        d.type = type;
        d.anim.setRig(&g->typeModel(type).rig);
        d.anim.play("idle");
        d.maxHp = d.hp = g->demonTypes[type].health;
        d.alive = true;
        d.stun = d.cooldown = 0;
        d.slash = 0;
        d.mode = ReaperScene::Demon::Mode::Chase;
        d.engaged = -1;
        const auto& t = g->demonTypes[type];
        d.pos = d.home = d.prevPos = g->player.pos + ahead * dist;
        d.pos.y = d.home.y = t.middle * t.size;
    };
    auto rest = [&]() { g->godMode = true; run(150); g->godMode = false; g->health = g->maxHealth = 1000; };
    for (auto& d : g->demons) d.alive = false;
    run(30);
    auto& d = g->demons[0];
    // Up close it slashes, left then right, for its slash damage.
    rest();
    place(d, bear, 1.9f);
    int firstSlash = 0;
    for (int i = 0; i < 60 * 5 && approx(g->health, g->maxHealth); ++i) {
        g->player.teleport(g->player.pos);
        g->player.facing = f;
        e.frame(frame, in);
        if (!firstSlash && d.slash) firstSlash = d.slash;
    }
    CHECK(firstSlash == 1 && approx(g->maxHealth - g->health, bt.slashDamage));
    rest();
    d.pos = g->player.pos + ahead * 1.9f;
    d.pos.y = bt.middle * bt.size;
    d.cooldown = 0;
    for (int i = 0; i < 60 * 5 && approx(g->health, g->maxHealth); ++i) {
        g->player.teleport(g->player.pos);
        e.frame(frame, in);
    }
    CHECK(d.slash == 2 && approx(g->maxHealth - g->health, bt.slashDamage));   // the other paw
    // From further off it charges and bites.
    rest();
    place(d, bear, bt.range);
    bool charged = false;
    for (int i = 0; i < 60 * 8 && approx(g->health, g->maxHealth); ++i) {
        g->player.teleport(g->player.pos);
        g->player.facing = f;
        e.frame(frame, in);
        if (d.mode == ReaperScene::Demon::Mode::Lunge && !d.slash) charged = true;
    }
    CHECK(charged && approx(g->maxHealth - g->health, bt.damage));
    // The red one: exactly two fireballs from its back as it charges, one to
    // each side of Grim.
    rest();
    d.alive = false;
    g->enemyShots.clear();
    auto& r = g->demons[1];
    place(r, red, rt.range);
    std::vector<ReaperScene::EnemyShot> shots;
    for (int i = 0; i < 60 * 8 && shots.size() < 2; ++i) {
        g->player.teleport(g->player.pos);
        g->player.facing = f;
        size_t before = g->enemyShots.size();
        e.frame(frame, in);
        for (size_t k = before; k < g->enemyShots.size(); ++k) shots.push_back(g->enemyShots[k]);
    }
    CHECK(shots.size() == 2 && r.mode == ReaperScene::Demon::Mode::Lunge && !r.slash);
    if (shots.size() == 2) {
        Vec3 side(r.lungeDir.z, 0, -r.lungeDir.x);
        float s0 = dot(shots[0].vel, side), s1 = dot(shots[1].vel, side);
        CHECK(s0 * s1 < 0);                                        // one each way
        CHECK(shots[0].pos.y > 1.0f && shots[1].pos.y > 1.0f);     // from its back, up high
        CHECK(approx(shots[0].damage, rt.chargeShotDamage) && approx(shots[1].damage, rt.chargeShotDamage));
    }
    run(60);
    int count = 0;
    for (const auto& sh : g->enemyShots) if (sh.type == red) ++count;
    CHECK(count <= 2);   // and no more
    g->godMode = true;
    run(120);
}

static void testSoulBatPack() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    for (auto& d : g->demons) d.alive = false;
    for (int i = 0; i < 60; ++i) e.frame(frame, in);
    g->health = g->maxHealth = 100000;   // let them bite all they like
    float facing = g->player.facing;
    Vec3 ahead(std::sin(facing), 0, std::cos(facing));
    // Five bats, all in front of Grim; the first is a little nearer, so it is
    // the first to go for him.
    std::vector<int> pack;
    for (size_t k = 0; k < g->demons.size() && pack.size() < 5; ++k)
        if (g->demonTypes[g->demons[k].type].swoop) pack.push_back(static_cast<int>(k));
    CHECK(pack.size() == 5);
    for (size_t i = 0; i < pack.size(); ++i) {
        auto& d = g->demons[pack[i]];
        d.alive = true;
        d.hp = d.maxHp;
        d.stun = d.cooldown = 0;
        d.engaged = -1;
        d.mode = ReaperScene::Demon::Mode::Chase;
        Vec3 side(ahead.z, 0, -ahead.x);
        d.home = d.pos = g->player.pos + ahead * (i == 0 ? 6.0f : 8.5f) + side * (static_cast<float>(i) - 2.0f) + Vec3(0, 0.8f, 0);
    }
    int mostAttacking = 0;
    float closest = 9;
    bool left = false, right = false, behind = false;
    for (int step = 0; step < 600; ++step) {
        g->player.teleport(g->player.pos);
        g->player.facing = facing;           // Grim stands still, facing the same way
        e.frame(frame, in);
        int attacking = 0;
        for (int k : pack) {
            const auto& d = g->demons[k];
            if (d.mode == ReaperScene::Demon::Mode::Windup || d.mode == ReaperScene::Demon::Mode::Lunge) ++attacking;
        }
        mostAttacking = std::max(mostAttacking, attacking);
        if (step > 120) {
            for (size_t i = 0; i < pack.size(); ++i)
                for (size_t j = i + 1; j < pack.size(); ++j) {
                    const auto& a = g->demons[pack[i]];
                    const auto& b = g->demons[pack[j]];
                    if (a.mode != ReaperScene::Demon::Mode::Lunge && b.mode != ReaperScene::Demon::Mode::Lunge)
                        closest = std::fmin(closest, length(a.pos - b.pos));
                }
            // Where the followers are, in Grim's frame (+x his left, +z ahead).
            for (size_t i = 1; i < pack.size(); ++i) {
                Vec3 o = g->demons[pack[i]].pos - g->player.pos;
                float lx = o.x * std::cos(facing) - o.z * std::sin(facing);
                float lz = o.x * std::sin(facing) + o.z * std::cos(facing);
                if (lx > 2.0f && std::fabs(lz) < 1.5f) left = true;
                if (lx < -2.0f && std::fabs(lz) < 1.5f) right = true;
                if (lz < -2.0f && std::fabs(lx) < 1.5f) behind = true;
            }
        }
    }
    CHECK(g->attackRank(g->demons[pack[0]]) == 0);           // the first in leads
    CHECK(mostAttacking >= 1 && mostAttacking <= g->tuning.maxAttackers);
    CHECK(left && right && behind);                           // the rest flank him
    std::printf("  closest two bats came (not lunging): %.2f m\n", closest);
    CHECK(closest > 0.6f);                                    // and keep apart
    CHECK(g->health < g->maxHealth);                          // and they do bite
}

static void testRangedBats() {
    std::string err;
    RigModel red, ball;
    CHECK(red.load(std::string(ASSETS_DIR) + "/platformer/enemies/soul_bat_red/soul_bat_red.txt", &err));
    CHECK(ball.load(std::string(ASSETS_DIR) + "/platformer/enemies/fireball/fireball.txt", &err));
    CHECK(red.meshes().size() == 22 && ball.meshes().size() == 1);
    for (const char* a : {"fly", "aim", "spit", "hurt"}) CHECK(red.rig.findAnim(a) >= 0);
    CHECK(red.rig.findPart("bat_muzzle") >= 0 && ball.rig.findAnim("spin") >= 0);

    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    int redType = g->demonTypeIndex("soul_bat_red");
    CHECK(redType >= 0 && g->demonTypes[redType].ranged);
    for (auto& d : g->demons) d.alive = false;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    run(60);
    float facing = g->player.facing;
    Vec3 ahead(std::sin(facing), 0, std::cos(facing)), side(ahead.z, 0, -ahead.x);
    std::vector<int> reds, melee;
    for (size_t k = 0; k < g->demons.size(); ++k) {
        if (g->demons[k].type == redType) reds.push_back(static_cast<int>(k));
        else if (g->demonTypes[g->demons[k].type].swoop) melee.push_back(static_cast<int>(k));
    }
    CHECK(reds.size() >= 4 && melee.size() >= 4);
    auto wake = [&](int k, const Vec3& at) -> ReaperScene::Demon& {
        auto& d = g->demons[k];
        d.alive = true;
        d.hp = d.maxHp;
        d.stun = 0;
        d.cooldown = 0;
        d.engaged = -1;
        d.mode = ReaperScene::Demon::Mode::Chase;
        d.home = d.pos = at;
        d.melee = false;
        d.shotWait = 0;
        d.spitIn = -1;
        return d;
    };
    auto flatDist = [&](const ReaperScene::Demon& d) {
        return length(Vec3(d.pos.x - g->player.pos.x, 0, d.pos.z - g->player.pos.z));
    };
    auto stand = [&]() { g->player.teleport(g->player.pos); g->player.facing = facing; };
    const auto& rt = g->demonTypes[redType];
    CHECK(approx(rt.shotCooldown, 5.0f) && rt.meleeRange > 2.0f && rt.spitAt > 0);

    // Alone, it hangs back about keep metres away, warns, then shoots; the
    // shot leaves its mouth and, if Grim stands still, hits him for its damage.
    g->health = g->maxHealth = 1000;
    auto& r0 = wake(reds[0], g->player.pos + ahead * 5.0f + Vec3(0, 1.4f, 0));
    bool warned = false, shotFromMouth = false;
    float before = g->health;
    for (int i = 0; i < 420 && approx(g->health, before); ++i) {
        stand();
        size_t shots = g->enemyShots.size();
        e.frame(frame, in);
        if (r0.anim.current() == "aim") warned = true;
        if (g->enemyShots.size() > shots) {
            CHECK(warned);
            shotFromMouth = length(g->enemyShots.back().pos - r0.pos) < 0.5f;
            CHECK(flatDist(r0) > 6.5f);                       // it backed off to its distance first
        }
    }
    CHECK(warned && shotFromMouth);
    CHECK(approx(g->health, before - g->demonTypes[redType].damage));

    // Walk at it: it backs away.
    run(60);
    in.moveY = 1;
    g->player.facing = std::atan2(r0.pos.x - g->player.pos.x, r0.pos.z - g->player.pos.z);
    float nearest = 99;
    for (int i = 0; i < 120; ++i) { e.frame(frame, in); nearest = std::fmin(nearest, flatDist(r0)); }
    in.moveY = 0;
    CHECK(nearest > 4.5f);

    // Rolling through a shot: no damage.
    g->enemyShots.clear();
    r0.cooldown = 99;
    ReaperScene::EnemyShot shot;
    shot.pos = g->player.pos + ahead * 3.0f + Vec3(0, 0.3f, 0);
    shot.vel = ahead * -11.0f;
    shot.life = 2;
    shot.damage = 10;
    shot.type = redType;
    g->enemyShots.push_back(shot);
    before = g->health;
    in.dodgePressed = true;
    e.frame(frame, in);
    in.dodgePressed = false;
    run(30);
    CHECK(approx(g->health, before));
    run(90);
    // A scythe swing cuts a shot out of the air.
    g->enemyShots.clear();
    before = g->health;
    stand();
    g->enemyShots.push_back(shot);
    g->enemyShots.back().pos = g->player.pos + ahead * 2.2f + Vec3(0, 0.3f, 0);
    g->enemyShots.back().vel = ahead * -2.0f;
    in.attackPressed = true;
    e.frame(frame, in);
    in.attackPressed = false;
    run(25);
    CHECK(g->enemyShots.empty() && approx(g->health, before));
    run(60);
    r0.alive = false;

    // Seamless: its fireball grows in its mouth while it aims; then the spit
    // thrusts forward from the aim pose and the shot leaves at its peak
    // (spit_at in), from where its mouth is at that moment. And no more than
    // one shot every five seconds.
    {
        g->enemyShots.clear();
        g->health = g->maxHealth = 100000;
        auto& r = wake(reds[0], g->player.pos + ahead * 8.0f + Vec3(0, 1.4f, 0));
        std::vector<float> shotAt;
        float clock = 0, spitStarted = -1;
        bool launchedAtPeak = true, fromMouth = true;
        for (int i = 0; i < 60 * 16; ++i) {
            stand();
            size_t shots = g->enemyShots.size();
            bool wasSpitting = r.spitIn >= 0;
            Vec3 mouth = g->demonSocket(r, "muzzle");
            e.frame(frame, in);
            clock += frame;
            if (!wasSpitting && r.spitIn >= 0) {
                spitStarted = clock;
                CHECK(r.anim.current() == "spit");
            }
            if (g->enemyShots.size() > shots) {
                shotAt.push_back(clock);
                const auto& sh = g->enemyShots.back();
                // Where the mouth was a moment ago, plus at most a frame of flight.
                if (length(sh.pos - mouth) > 0.35f + length(sh.vel) * frame) fromMouth = false;
                if (spitStarted < 0 || clock - spitStarted < rt.spitAt - 0.01f || clock - spitStarted > rt.spitAt + 0.05f)
                    launchedAtPeak = false;
                spitStarted = -1;
            }
        }
        CHECK(shotAt.size() >= 2 && shotAt.size() <= 4);
        CHECK(launchedAtPeak && fromMouth);
        for (size_t k = 1; k < shotAt.size(); ++k) CHECK(shotAt[k] - shotAt[k - 1] >= 5.0f - 0.02f);

        // Come close and it bites instead (no shots); step well away and it
        // goes back to shooting.
        g->enemyShots.clear();
        r.shotWait = 0;
        r.cooldown = 0;
        r.mode = ReaperScene::Demon::Mode::Chase;
        r.pos = g->player.pos + ahead * 2.5f + Vec3(0, 1.4f, 0);
        bool wentMelee = false, lunged = false;
        float hp = g->health;
        for (int i = 0; i < 60 * 5 && !(lunged && g->health < hp); ++i) {
            stand();
            e.frame(frame, in);
            if (r.melee) wentMelee = true;
            if (r.mode == ReaperScene::Demon::Mode::Lunge) lunged = true;
        }
        CHECK(wentMelee && lunged && g->health < hp);
        CHECK(g->enemyShots.empty());
        run(60);
        g->enemyShots.clear();
        r.mode = ReaperScene::Demon::Mode::Chase;
        r.pos = g->player.pos + ahead * (rt.meleeRange + 5.0f) + Vec3(0, 1.4f, 0);
        r.shotWait = 0;
        r.cooldown = 0;
        bool shotAgain = false;
        for (int i = 0; i < 60 * 5 && !shotAgain; ++i) {
            stand();
            e.frame(frame, in);
            if (!g->enemyShots.empty()) shotAgain = true;
        }
        CHECK(!r.melee && shotAgain);
        r.alive = false;
        g->enemyShots.clear();
    }

    // With a melee pack fighting him, the shooters stay behind it; spread
    // out; and no more than max_ranged_attackers aim at once.
    for (int i = 0; i < 4; ++i)
        wake(melee[i], g->player.pos + ahead * 6.0f + side * (static_cast<float>(i) - 1.5f) + Vec3(0, 0.8f, 0));
    for (int i = 0; i < 4; ++i)
        wake(reds[i], g->player.pos + ahead * 10.0f + side * (static_cast<float>(i) * 2.0f - 3.0f) + Vec3(0, 1.4f, 0));
    g->health = g->maxHealth = 100000;
    int mostAiming = 0;
    bool behind = true;
    float closestShooters = 99;
    for (int step = 0; step < 600; ++step) {
        stand();
        e.frame(frame, in);
        int aiming = 0;
        float meleeOut = 0, redIn = 99;
        for (int i = 0; i < 4; ++i) {
            const auto& m = g->demons[melee[i]];
            if (m.mode != ReaperScene::Demon::Mode::Lunge && m.mode != ReaperScene::Demon::Mode::Recover)
                meleeOut = std::fmax(meleeOut, flatDist(m));
            const auto& r = g->demons[reds[i]];
            if (r.mode == ReaperScene::Demon::Mode::Windup) ++aiming;
            redIn = std::fmin(redIn, flatDist(r));
            for (int j = i + 1; j < 4; ++j) closestShooters = std::fmin(closestShooters, length(r.pos - g->demons[reds[j]].pos));
        }
        mostAiming = std::max(mostAiming, aiming);
        if (step > 240 && redIn < meleeOut + 0.5f) behind = false;
    }
    CHECK(behind);
    CHECK(mostAiming >= 1 && mostAiming <= g->tuning.maxRangedAttackers);
    CHECK(closestShooters > 0.8f);
}

static void testHara() {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float frame = 1.0f / 60.0f;
    CHECK(g->error().empty());
    for (auto& d : g->demons) d.alive = false;
    g->godMode = true;
    auto run = [&](int frames) { for (int i = 0; i < frames; ++i) e.frame(frame, in); };
    run(60);
    CHECK(g->haraWithGrim && g->haraAnimation() == "perch");

    // She sits on his left shoulder (his scythe hand is the right): to his
    // left of and above his torso joint.
    auto local = [&](const Vec3& p) {   // a point in Grim's frame (+x his left, +z ahead)
        Vec3 d = p - g->player.pos;
        float c = std::cos(g->player.facing), s = std::sin(g->player.facing);
        return Vec3(d.x * c - d.z * s, d.y, d.x * s + d.z * c);
    };
    Vec3 seat = local(g->haraPosition()), torso = local(g->grimTorso());
    CHECK(seat.x > torso.x + 0.15f && seat.y > torso.y + 0.35f && std::fabs(seat.z - torso.z) < 0.2f);

    // She stays put through every combo (no dodging). Most swings clear her;
    // the launcher (light, light, heavy) and heavy 1 brush past her head. This
    // checks it never gets worse than that.
    {
        float worst = 9;
        for (const char* combo : {"lll", "llh", "hh"}) {
            for (const char* k = combo; *k; ++k) {
                (*k == 'h' ? in.heavyPressed : in.attackPressed) = true;
                for (int i = 0; i < 26; ++i) {
                    e.frame(frame, in);
                    in.heavyPressed = in.attackPressed = false;
                    worst = std::fmin(worst, g->haraScytheGap());
                }
            }
            run(60);
        }
        std::printf("  closest the scythe came to Hara: %.3f m\n", worst);
        CHECK(worst > -0.15f);
    }

    // A fireball with nothing to aim at goes straight ahead and fizzles out.
    float facing = g->player.facing;
    in.firePressed = true;
    e.frame(frame, in);
    in.firePressed = false;
    CHECK(g->fireballs.empty() && g->haraAnimation() == "shoot");   // she rears back first
    run(8);
    CHECK(g->fireballs.size() == 1);
    Vec3 v = g->fireballs[0].vel;
    CHECK(std::fabs(std::atan2(v.x, v.z) - facing) < 0.05f && length(v) > 15);
    CHECK(length(g->fireballs[0].pos - g->haraMuzzle()) < 1.5f);
    run(90);
    CHECK(g->fireballs.empty() && g->haraAnimation() == "perch");

    // Aimed at a demon ahead: a Soul Bat dies to two, a red one (2 health)
    // takes 1 damage and lives.
    Vec3 ahead(std::sin(facing), 0, std::cos(facing));
    auto place = [&](int index, float dist) -> ReaperScene::Demon& {
        auto& d = g->demons[index];
        d.alive = true;
        d.hp = d.maxHp;
        d.stun = d.cooldown = 0;
        d.home = d.pos = g->player.pos + ahead * dist + Vec3(0, 0.6f, 0);
        return d;
    };
    g->tuning.demonAggroRange = 0;   // hold still
    auto& bat = place(0, 9);
    for (int shot = 0; shot < 2; ++shot) {
        CHECK(bat.alive);
        in.firePressed = true;
        e.frame(frame, in);
        in.firePressed = false;
        run(60);
    }
    CHECK(!bat.alive && g->fireballs.empty());
    run(60);
    auto& brute = place(2, 7);
    CHECK(brute.type == g->demonTypeIndex("soul_bat_red") && brute.maxHp >= 2);
    in.firePressed = true;
    e.frame(frame, in);
    in.firePressed = false;
    run(60);
    CHECK(brute.alive && brute.hp == brute.maxHp - 1);

    // Holding the trigger keeps firing, one every fireball_cooldown.
    brute.alive = false;
    run(30);
    int launched = 0;
    size_t before = 0;
    in.fireHeld = true;
    for (int i = 0; i < 120; ++i) {      // two seconds
        e.frame(frame, in);
        if (g->fireballs.size() > before) ++launched;
        before = g->fireballs.size();
    }
    in.fireHeld = false;
    CHECK(launched >= 4 && launched <= 6);
    run(90);

    // A demon behind him is not aimed at.
    auto& behind = place(0, -6);
    in.firePressed = true;
    e.frame(frame, in);
    in.firePressed = false;
    run(8);
    CHECK(g->fireballs.size() == 1 && dot(g->fireballs[0].vel, ahead) > 0);
    run(90);
    CHECK(behind.alive);
    behind.alive = false;

    // Dodge roll: she hops off and over him, cannot fire meanwhile, and is
    // back on his shoulder when it ends.
    float perchY = g->haraPosition().y;
    in.dodgePressed = true;
    e.frame(frame, in);
    in.dodgePressed = false;
    CHECK(g->rolling() && g->haraHopping() && g->haraAnimation() == "hop");
    float top = 0, lowest = 99;
    for (int i = 0; i < 26; ++i) {
        if (i == 5) in.firePressed = true;
        e.frame(frame, in);
        in.firePressed = false;
        top = std::fmax(top, g->haraPosition().y);
        lowest = std::fmin(lowest, g->haraPosition().y - (g->player.pos.y - g->player.half.y));
    }
    CHECK(top > perchY + 0.5f && lowest > 1.0f && g->fireballs.empty());
    run(30);
    CHECK(!g->rolling() && !g->haraHopping() && g->haraAnimation() == "perch");
    seat = local(g->haraPosition());
    torso = local(g->grimTorso());
    CHECK(seat.x > torso.x + 0.15f && seat.y > torso.y + 0.35f);

    // Without Hara (parts of the game where Grim is alone): no fireballs.
    g->haraWithGrim = false;
    in.firePressed = true;
    e.frame(frame, in);
    in.firePressed = false;
    run(30);
    CHECK(g->fireballs.empty());
    in.sidekickPressed = true;           // F3 brings her back
    e.frame(frame, in);
    in.sidekickPressed = false;
    CHECK(g->haraWithGrim);
}

// Same order as ReaperScene::fixedUpdate: move the platforms, then the character,
// carrying him when he started the step standing on one.
static void stepRider(CollisionWorld& w, Character& c, const CharacterTuning& t, float dt, CharacterInput in = {}) {
    PlatformRide ride = w.stepPlatforms(dt, c.pos, c.half, c.grounded);
    in.riding = ride.riding;
    in.rideIndex = ride.index;
    in.rideDelta = ride.delta;
    in.rideVel = ride.velocity;
    c.update(dt, in, w, t);
}

static MovingPlatform makePlatform(Vec3 half, float speed, float pause, std::vector<Vec3> points) {
    MovingPlatform p;
    p.half = half;
    p.speed = speed;
    p.pause = pause;
    p.points = std::move(points);
    p.reset();
    return p;
}

static void testMovingPlatforms() {
    const float dt = 1.0f / 120.0f;

    // The path is a function of time: same steps, same place, on the line
    // between its points, waiting at a point for its pause.
    {
        CollisionWorld a, b;
        a.platforms.push_back(makePlatform({1, 0.25f, 1}, 2, 0.5f, {{0, 0, 0}, {2, 0, 0}}));
        b.platforms.push_back(makePlatform({1, 0.25f, 1}, 2, 0.5f, {{0, 0, 0}, {2, 0, 0}}));
        for (int i = 0; i < 60; ++i) {   // 0.5 s at 2 m/s: halfway along a 2 m leg
            a.stepPlatforms(dt, {}, {}, false);
            b.stepPlatforms(dt, {}, {}, false);
        }
        CHECK(approx(a.platforms[0].center.x, 1.0f, 0.02f) && approx(a.platforms[0].center.y, 0) &&
              approx(a.platforms[0].center.z, 0));
        CHECK(approx(a.platforms[0].center.x, b.platforms[0].center.x) &&
              approx(a.platforms[0].center.y, b.platforms[0].center.y));
        for (int i = 0; i < 60; ++i) a.stepPlatforms(dt, {}, {}, false);   // arrives, and starts its pause
        CHECK(approx(a.platforms[0].center.x, 2.0f, 0.02f));
        for (int i = 0; i < 48; ++i) a.stepPlatforms(dt, {}, {}, false);   // 0.4 s into a 0.5 s pause
        CHECK(approx(a.platforms[0].center.x, 2.0f, 0.02f));
        Vec3 before = a.platforms[0].center;
        a.stepPlatforms(dt, {}, {}, false);
        // Drawn between steps: prev is where this step started.
        CHECK(approx(a.platforms[0].prevCenter.x, before.x, 0.02f));
    }
    // It pauses in the middle of a longer path, then goes on, then comes back.
    {
        CollisionWorld w;
        w.platforms.push_back(makePlatform({1, 0.25f, 1}, 2, 0.25f, {{0, 0, 0}, {1, 0, 0}, {1, 2, 0}}));
        for (int i = 0; i < 60; ++i) w.stepPlatforms(dt, {}, {}, false);    // 0.5 s to the middle point
        CHECK(approx(w.platforms[0].center.x, 1, 0.02f) && approx(w.platforms[0].center.y, 0, 0.02f));
        for (int i = 0; i < 24; ++i) w.stepPlatforms(dt, {}, {}, false);    // still paused
        CHECK(approx(w.platforms[0].center.y, 0, 0.02f));
        for (int i = 0; i < 60; ++i) w.stepPlatforms(dt, {}, {}, false);    // pause ends, 0.5 s up the next leg
        CHECK(approx(w.platforms[0].center.x, 1, 0.05f) && w.platforms[0].center.y > 0.5f);
    }

    CharacterTuning tuning;
    // Standing on it: he is carried, and a draw between steps keeps his feet
    // on the slab (the two moves match, so he does not jitter on top of it).
    {
        CollisionWorld w;
        w.platforms.push_back(makePlatform({1.5f, 0.25f, 1.5f}, 2, 0, {{0, 2, 0}, {6, 2, 0}, {6, 5, 0}}));
        Character c;
        c.teleport({0, 2.25f + 0.9f, 0});
        for (int i = 0; i < 30; ++i) stepRider(w, c, tuning, dt);
        CHECK(c.grounded);
        int slipped = 0;
        for (int i = 0; i < 360; ++i) {   // 3 s: the flat leg, then the rise at the corner
            Vec3 prevG = c.pos;
            stepRider(w, c, tuning, dt);
            const MovingPlatform& p = w.platforms[0];
            for (float alpha : {0.0f, 0.5f, 1.0f}) {
                Vec3 g = lerp(prevG, c.pos, alpha);
                Vec3 pc = lerp(p.prevCenter, p.center, alpha);
                float feet = g.y - c.half.y;
                float top = pc.y + p.half.y;
                if (std::fabs(feet - top) > 0.02f || std::fabs(g.x - pc.x) > 0.02f || std::fabs(g.z - pc.z) > 0.02f)
                    ++slipped;
            }
        }
        CHECK(slipped == 0 && c.grounded);
        CHECK(c.pos.x > 2.0f);   // it actually took him somewhere
    }
    // Jumping off leaves the slab and keeps its sideways speed. Done early,
    // while the path is still the flat leg (the ride above goes past the corner).
    {
        CollisionWorld w;
        w.platforms.push_back(makePlatform({1.5f, 0.25f, 1.5f}, 2, 0, {{0, 2, 0}, {8, 2, 0}}));
        Character c;
        c.teleport({0, 2.25f + 0.9f, 0});
        for (int i = 0; i < 40; ++i) stepRider(w, c, tuning, dt);
        CHECK(c.grounded && c.pos.x > 0.2f);
        float top = w.platforms[0].center.y + w.platforms[0].half.y;
        CharacterInput jump;
        jump.jumpPressed = true;
        jump.jumpHeld = true;
        stepRider(w, c, tuning, dt, jump);
        CHECK(c.justJumped && !c.grounded);
        CHECK(approx(c.vel.x, 2.0f, 0.2f));          // the leg is along +x at 2 m/s
        CHECK(c.vel.y > 10.0f);                      // a real jump, not glued down
        for (int i = 0; i < 15; ++i) stepRider(w, c, tuning, dt);
        CHECK(!c.grounded);
        CHECK(c.pos.y - c.half.y > top + 0.3f);
    }

    // A platform moving into a wall carries him up to the wall and stops.
    // He stays on the near side.
    {
        CollisionWorld w;
        w.platforms.push_back(makePlatform({1.2f, 0.2f, 1.2f}, 3, 0, {{0, 1, 0}, {8, 1, 0}}));
        w.boxes.push_back({{3, 1.5f, 0}, {1, 2, 2}});   // left face at x = 2
        Character c;
        c.teleport({0, 1.2f + 0.9f, 0});
        for (int i = 0; i < 240; ++i) stepRider(w, c, tuning, dt);
        CHECK(c.pos.x + c.half.x <= 2.02f);
        CHECK(c.pos.x < 2.0f);
        CHECK(w.platforms[0].center.x > 3.0f);   // the platform itself keeps going
    }
    // Rising into a ceiling: his head stops on it.
    {
        CollisionWorld w;
        w.platforms.push_back(makePlatform({1.2f, 0.2f, 1.2f}, 3, 0, {{0, 1, 0}, {0, 8, 0}}));
        w.boxes.push_back({{0, 5, 0}, {3, 1.5f, 3}});   // bottom face at y = 3.5
        Character c;
        c.teleport({0, 1.2f + 0.9f, 0});
        for (int i = 0; i < 240; ++i) stepRider(w, c, tuning, dt);
        CHECK(c.pos.y + c.half.y <= 3.52f);
        CHECK(w.platforms[0].center.y > 4.0f);
    }
    // Dropping through the floor leaves him standing on the floor.
    {
        CollisionWorld w;
        w.boxes.push_back({{0, -0.5f, 0}, {6, 0.5f, 6}});
        w.platforms.push_back(makePlatform({1.2f, 0.2f, 1.2f}, 4, 0, {{0, 2, 0}, {0, -4, 0}}));
        Character c;
        c.teleport({0, 2.2f + 0.9f, 0});
        for (int i = 0; i < 240; ++i) stepRider(w, c, tuning, dt);
        CHECK(c.grounded && approx(c.pos.y, 0.9f, 0.05f));
    }
    // Shoved from the side, he slides until a wall and does not pass through it.
    {
        CollisionWorld w;
        w.boxes.push_back({{0, -0.5f, 0}, {20, 0.5f, 8}});          // floor, top at y = 0
        w.boxes.push_back({{3.0f, 1.0f, 0}, {0.5f, 2, 2}});         // left face at x = 2.5
        w.platforms.push_back(makePlatform({1, 0.9f, 1}, 3, 0, {{-3, 0.9f, 0}, {6, 0.9f, 0}}));
        Character c;
        c.teleport({0, 0.9f, 0});
        for (int i = 0; i < 30; ++i) stepRider(w, c, tuning, dt);
        for (int i = 0; i < 240; ++i) stepRider(w, c, tuning, dt);
        CHECK(c.pos.x > 0.4f);
        CHECK(c.pos.x + c.half.x <= 2.52f);
    }

    // The graveyard test level's slab is wired into the real step: Grim
    // standing on it is carried, and a jump rises off it faster than it climbs.
    {
        Engine e;
        auto owned = std::make_unique<ReaperScene>(std::string(ASSETS_DIR) + "/platformer", "level1.txt");
        ReaperScene* g = owned.get();
        e.push(std::move(owned));
        if (!g->error().empty()) std::printf("platform data error: %s\n", g->error().c_str());
        CHECK(g->error().empty());
        CHECK(g->world.platforms.size() == 1);
        CHECK(g->world.platforms[0].points.size() == 3);
        CHECK(approx(g->world.platforms[0].speed, 1.5f) && approx(g->world.platforms[0].pause, 0.75f));
        for (auto& d : g->demons) d.alive = false;
        {
            const MovingPlatform& p = g->world.platforms[0];
            g->player.teleport(p.center + Vec3(0, p.half.y + g->player.half.y + 0.02f, 0));
        }
        Input in;
        const float frame = 1.0f / 60.0f;
        for (int i = 0; i < 30; ++i) e.frame(frame, in);
        CHECK(g->player.grounded);
        Vec3 p0 = g->player.pos;
        Vec3 c0 = g->world.platforms[0].center;
        for (int i = 0; i < 60; ++i) e.frame(frame, in);
        Vec3 dp = g->player.pos - p0;
        Vec3 dc = g->world.platforms[0].center - c0;
        CHECK(approx(dp.x, dc.x, 0.05f) && approx(dp.y, dc.y, 0.05f) && approx(dp.z, dc.z, 0.05f));
        CHECK(length(dc) > 0.4f && g->player.grounded && g->player.pos.y > 1.2f);
        float py = g->player.pos.y;
        float cy = g->world.platforms[0].center.y;
        in.jumpPressed = true;
        in.jumpHeld = true;
        e.frame(frame, in);
        in.jumpPressed = false;
        for (int i = 0; i < 8; ++i) e.frame(frame, in);
        CHECK(g->player.pos.y - py > g->world.platforms[0].center.y - cy + 0.25f);
        CHECK(!g->player.grounded);
    }
}

int main() {
    testMath();
    testQuat();
    testDataFile();
    testCollision();
    testCharacter();
    testRig();
    testPoseBetweenSteps();
    testMeshAndBones();
    testEngine();
    testGame();
    testCombos();
    testCombat();
    testReloadKeepsModels();
    testSoulBat();
    testSoulHound();
    testSolids();
    testTheCell();
    testBungalow();
    testHorde();
    testRedHound();
    testGoblins();
    testRedGoblins();
    testSoulCats();
    testSoulBears();
    testSoulBatPack();
    testRangedBats();
    testHara();
    testMovingPlatforms();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
