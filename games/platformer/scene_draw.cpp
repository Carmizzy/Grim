// Drawing the scene and the HUD.
#include "reaper_scene.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace eng;

void ReaperScene::draw(Engine&, Renderer& r, float alpha) {
    r.setClearColor(sky_);
    Vec3 p = lerp(prevPos_, player.pos, alpha);
    Vec3 feet = p - Vec3(0, player.half.y, 0);

    // The camera follows height changes gently so jumps do not shake the view.
    if (!cameraYSet_) { cameraY_ = p.y; cameraYSet_ = true; }
    cameraY_ = lerpf(cameraY_, p.y, 1.0f - std::exp(-8.0f * frameDt_));
    camera.target = Vec3(p.x, cameraY_ + 0.6f, p.z);
    Vec3 shake;
    if (shake_ > 0) {
        float t = static_cast<float>(clock_) * 60.0f, k = shake_ * shake_ * 0.6f;
        shake = Vec3(std::sin(t * 1.7f), std::sin(t * 2.3f + 1.0f), std::sin(t * 1.3f + 2.0f)) * k;
    }
    // Keep the camera on Grim's side of walls: if something solid is between
    // them, come in in front of it (at once), and ease back out after.
    Vec3 back = camera.position() - camera.target;
    float room = world.clearTo(camera.target, camera.position());
    float want = room >= 1.0f ? 1.0f : std::fmax(0.08f, room - 0.35f / std::fmax(0.5f, camera.distance));
    camReach_ = want < camReach_ ? want : lerpf(camReach_, want, 1.0f - std::exp(-3.0f * frameDt_));
    Vec3 eye = camera.target + back * camReach_ + shake;
    r.setCamera(eye, camera.target + shake, camera.fov);
    // How much shape detail a model may drop: the size of one pixel at its
    // distance (in its own units). Far models draw a lighter copy that looks
    // the same at that size, which keeps the frame rate up in big fights.
    float pixel = 2.0f * std::tan(radians(camera.fov) * 0.5f) / static_cast<float>(std::max(1, r.screenHeight()));
    auto detail = [&](const Vec3& at, float scale) {
        return length(at - eye) * pixel * lodPixels / std::fmax(0.01f, scale);
    };

    // The map, always at full detail: some of it is always right by the camera.
    if (mapModel_) mapModel_->draw(r, mapAnim_, Mat4::identity(), nullptr, alpha, 0.0f);
    // The horde altar, a stand-in of blocks: a stepped stone plinth, a slab
    // on top, and a soul-fire floating over it (purple and slow when it can
    // be used, red and quick while the horde runs).
    if (altarSet_) {
        Color stone{78, 70, 92, 255}, dark{52, 46, 64, 255}, trim{150, 120, 70, 255};
        auto block = [&](float y, float sx, float sy, float sz, Color c) {
            r.drawShape(Shape::Box, Mat4::translate(altar_ + Vec3(0, y, 0)) * Mat4::scale(Vec3(sx, sy, sz)), c);
        };
        block(0.12f, 1.4f, 0.24f, 1.0f, dark);
        block(0.55f, 0.9f, 0.7f, 0.6f, stone);
        block(0.96f, 1.2f, 0.12f, 0.85f, trim);
        block(1.1f, 1.1f, 0.16f, 0.75f, stone);
        float tt = static_cast<float>(clock_);
        bool live = hordeRunning();
        float pulse = 0.5f + 0.5f * std::sin(tt * (live ? 7.0f : 2.5f));
        Vec3 fire = altar_ + Vec3(0, 1.65f + 0.08f * std::sin(tt * 1.7f), 0);
        float s = 0.32f + 0.06f * pulse;
        Color outer = live ? Color{255, 70, 40, 250} : Color{170, 110, 255, 250};
        Color inner = live ? Color{255, 220, 150, 250} : Color{235, 215, 255, 250};
        r.drawShape(Shape::Sphere, Mat4::translate(fire) * Mat4::scale(Vec3(s, s * 1.3f, s)), outer);
        r.drawShape(Shape::Sphere, Mat4::translate(fire) * Mat4::scale(Vec3(s * 0.5f, s * 0.7f, s * 0.5f)), inner);
    }
    for (const LevelBox& b : levelBoxes_)
        r.drawShape(Shape::Box, Mat4::translate(b.box.center) * Mat4::scale(b.box.half * 2.0f), b.color);
    // Between steps, like Grim: prev at the start of the step, current at the end.
    for (const MovingPlatform& p : world.platforms) {
        Vec3 c = lerp(p.prevCenter, p.center, alpha);
        r.drawShape(Shape::Box, Mat4::translate(c) * Mat4::scale(p.half * 2.0f), p.color);
    }

    float t = static_cast<float>(clock_);
    for (size_t i = 0; i < souls.size(); ++i) {
        float bob = 0.08f * std::sin(t * 6.0f + static_cast<float>(i));
        Vec3 c = lerp(souls[i].prev, souls[i].pos, alpha) + Vec3(0, bob, 0);
        r.drawShape(Shape::Sphere, Mat4::translate(c) * Mat4::scale(Vec3(0.40f, 0.40f, 0.40f)),
                    Color{170, 240, 255, 255});
        r.drawShape(Shape::Sphere, Mat4::translate(c + Vec3(0, 0.28f, 0)) * Mat4::scale(Vec3(0.20f, 0.32f, 0.20f)),
                    Color{215, 250, 255, 255});
    }

    // A soft round shadow under each enemy, so it is easy to read how high
    // it is flying (and where it is when it dives).
    for (const Demon& d : demons) {
        if (!d.alive) continue;
        Vec3 at = lerp(d.prevPos, d.pos, alpha);
        float size = demonTypes[d.type].size;
        float gy = 0;
        if (!world.groundBelow(at, Vec3(0.3f, 0.3f, 0.3f) * size, gy)) continue;
        float s2 = clampf(0.9f * size - (at.y - gy) * 0.08f, 0.25f, 0.9f * size);
        r.drawShape(Shape::Cylinder, Mat4::translate(Vec3(at.x, gy + 0.012f, at.z)) * Mat4::scale(Vec3(s2, 0.02f, s2)),
                    Color{22, 16, 32, 255});
    }

    const Color hitColor{255, 255, 255, 255};
    for (const Demon& d : demons) {
        if (!d.alive) continue;
        float size = demonTypes[d.type].size;
        Vec3 at = lerp(d.prevPos, d.pos, alpha);
        float facing = d.prevFacing + wrapAngle(d.facing - d.prevFacing) * alpha;
        typeModels_[d.type]->draw(r, d.anim, demonRoot(d, at, facing),
                                  d.flash > 0 ? &hitColor : nullptr, alpha, detail(at, size));
    }

    // A round shadow on the ground below shows where Grim will land.
    float groundY = 0;
    if (world.groundBelow(p, player.half, groundY)) {
        float height = feet.y - groundY;
        float size = clampf(1.1f - height * 0.06f, 0.4f, 1.1f);
        r.drawShape(Shape::Cylinder, Mat4::translate(Vec3(p.x, groundY + 0.01f, p.z)) *
                    Mat4::scale(Vec3(size, 0.02f, size)), Color{20, 15, 30, 255});
    }

    // Grim. A double jump adds a forward flip around the body's middle.
    Mat4 root = Mat4::translate(feet) * Mat4::rotY(prevFacing_ + wrapAngle(player.facing - prevFacing_) * alpha);
    if (flip_ < 1.0f)
        root = root * Mat4::translate(Vec3(0, 0.9f, 0)) * Mat4::rotX(flip_ * 2.0f * PI) *
               Mat4::translate(Vec3(0, -0.9f, 0));
    // Just hurt: he flashes red, then flickers while he cannot be hurt.
    const Color hurtTint{255, 80, 80, 255};
    bool visible = !dead() && !(invulnerable_ > 0 && invulnerable_ < tuning.hurtInvulnerable - 0.15f &&
                                static_cast<int>(clock_ * 20) % 2 == 0);
    const Color* tint = hurtTimer_ > tuning.hurtStun - 0.12f ? &hurtTint : nullptr;
    // Grim and Hara are what the player watches, close up: they only drop
    // detail well under a pixel (thin layers like his laces stay put).
    const float heroDetail = 0.4f;
    if (visible) hero_.draw(r, heroAnim_, root, tint, alpha, detail(p, 1.0f) * heroDetail);
    // Hara, on his shoulder (or hopping over him while he rolls).
    if (visible && haraWithGrim && hara_.hasMeshes()) {
        heroAnim_.matrices(root, heroMats_, alpha);
        Mat4 haraRoot = haraTransform(root);
        hara_.draw(r, haraAnim_, haraRoot, tint, alpha,
                   detail(Vec3(haraRoot.m[12], haraRoot.m[13], haraRoot.m[14]), tuning.haraSize) * heroDetail);
    }
    for (Animator& a : projectileAnims_) a.update(frameDt_);
    // Breaths of fire: the flame model from the mouth, stretched to its reach.
    for (const Demon& d : demons) {
        if (!d.alive || d.breathing <= 0) continue;
        const DemonType& st = demonTypes[d.type];
        if (st.projectileModel < 0 || !projectileModels_[st.projectileModel]->hasMeshes()) continue;
        float grow = std::fmin(1.0f, (st.breath - d.breathing) / 0.15f) * std::fmin(1.0f, d.breathing / 0.12f);
        float flick = 1.0f + 0.08f * std::sin(t * 43.0f + static_cast<float>(d.type));
        float len = st.breathRange / 1.25f * grow;       // the model is 1.25 long
        // Widened towards the cone's width (the model is about 0.4 across).
        float wide = (1.5f + 2.5f * std::tan(radians(st.breathCone)) * st.breathRange) * std::fmax(0.3f, grow) * flick;
        Vec3 mouth = demonSocket(d, "muzzle");
        float facing = d.prevFacing + wrapAngle(d.facing - d.prevFacing) * alpha;
        RigModel& pm = *projectileModels_[st.projectileModel];
        pm.draw(r, projectileAnims_[st.projectileModel],
                Mat4::translate(mouth) * Mat4::rotY(facing) * Mat4::scale(Vec3(wide, wide * 0.8f, len)), nullptr, 1.0f, 0.0f);
    }
    // A spitter's fireball, growing in its mouth while it aims and held there
    // through the thrust of its spit; it reaches full size as it leaves, so
    // the shot that flies is the one it was holding.
    for (const Demon& d : demons) {
        const DemonType& st = demonTypes[d.type];
        if (!d.alive || !st.ranged || st.breath > 0 || d.melee || d.mode != Demon::Mode::Windup) continue;
        if (st.projectileModel < 0 || !projectileModels_[st.projectileModel]->hasMeshes()) continue;
        float k = d.spitIn >= 0 ? 1.0f : clampf(1.0f - d.modeTimer / std::fmax(0.01f, st.aim), 0.0f, 1.0f);
        k = k * k * (3.0f - 2.0f * k);                    // eased: a spark that swells
        float size = st.shotSize * std::fmax(0.05f, k) * (1.0f + 0.06f * std::sin(t * 37.0f));
        float facing = d.prevFacing + wrapAngle(d.facing - d.prevFacing) * alpha;
        RigModel& pm = *projectileModels_[st.projectileModel];
        pm.draw(r, projectileAnims_[st.projectileModel],
                Mat4::translate(demonSocket(d, "muzzle")) * Mat4::rotY(facing) * Mat4::scale(Vec3(size, size, size)),
                nullptr, 1.0f, 0.0f);
    }
    for (const EnemyShot& sh : enemyShots) {
        const DemonType& st = demonTypes[sh.type];
        float sp = length(sh.vel);
        Vec3 dir = sp > 1e-4f ? sh.vel * (1.0f / sp) : Vec3(0, 0, 1);
        if (st.projectileModel >= 0 && projectileModels_[st.projectileModel]->hasMeshes()) {
            RigModel& pm = *projectileModels_[st.projectileModel];
            float yaw = std::atan2(dir.x, dir.z), pitch = -std::asin(clampf(dir.y, -1, 1));
            pm.draw(r, projectileAnims_[st.projectileModel], Mat4::translate(lerp(sh.prev, sh.pos, alpha)) * Mat4::rotY(yaw) * Mat4::rotX(pitch) *
                                      Mat4::scale(Vec3(st.shotSize, st.shotSize, st.shotSize)),
                    nullptr, 1.0f, detail(sh.pos, st.shotSize));
        } else {
            r.drawShape(Shape::Sphere, Mat4::translate(lerp(sh.prev, sh.pos, alpha)) * Mat4::scale(Vec3(0.36f, 0.36f, 0.36f)), Color{255, 90, 20, 250});
        }
    }
    for (const Fireball& f : fireballs) {
        float flick = 1.0f + 0.12f * std::sin(t * 50.0f + f.life * 30.0f);
        Vec3 at = lerp(f.prev, f.pos, alpha);
        r.drawShape(Shape::Sphere, Mat4::translate(at) * Mat4::scale(Vec3(0.34f, 0.34f, 0.34f) * flick),
                    Color{255, 110, 20, 250});
        r.drawShape(Shape::Sphere, Mat4::translate(at) * Mat4::scale(Vec3(0.2f, 0.2f, 0.2f)),
                    Color{255, 240, 150, 250});
    }
    particles.draw(r, alpha);
    drawHud(r);
}

void ReaperScene::drawHud(Renderer& r) {
    int w = r.screenWidth(), h = r.screenHeight();
    // Red flash round the edge of the screen when Grim is hit.
    if (flash_ > 0) {
        for (int ring = 0; ring < 4; ++ring) {
            int t = 26 + ring * 26;
            std::uint8_t a = static_cast<std::uint8_t>(flash_ * (80 - ring * 17));
            Color c{200, 0, 10, a};
            r.drawRect(0, 0, w, t, c);
            r.drawRect(0, h - t, w, t, c);
            r.drawRect(0, t, t, h - 2 * t, c);
            r.drawRect(w - t, t, t, h - 2 * t, c);
        }
    }
    // Health bars over demons that have been hit, and the damage numbers.
    for (const Demon& d : demons) {
        if (!d.alive || (d.barTimer <= 0 && d.hp >= d.maxHp)) continue;
        float sx, sy;
        const DemonType& type = demonTypes[d.type];
        if (!r.project(d.pos + Vec3(0, 0.75f * type.size, 0), sx, sy)) continue;
        int bw = static_cast<int>(60 * type.size), bx = static_cast<int>(sx) - bw / 2, by = static_cast<int>(sy);
        r.drawRect(bx - 2, by - 2, bw + 4, 10, Color{10, 6, 12, 200});
        r.drawRect(bx, by, bw * std::max(0, d.hp) / d.maxHp, 6, type.body);
    }
    for (const DamageNumber& n : damageNumbers) {
        float sx, sy;
        if (!r.project(n.pos, sx, sy)) continue;
        Color c = n.color;
        c.a = static_cast<std::uint8_t>(255 * std::fmin(1.0f, (0.9f - n.age) / 0.35f));
        r.drawText(n.text, static_cast<int>(sx) - 8 * static_cast<int>(n.text.size()), static_cast<int>(sy), n.size, c);
    }

    // Grim's health bar: red, with a pale marker that trails a hit away.
    char buf[200];
    const int hx = 20, hy = 18, hw = 320, hh = 22;
    r.drawRect(hx - 3, hy - 3, hw + 6, hh + 6, Color{12, 8, 16, 220});
    r.drawRect(hx, hy, static_cast<int>(hw * shownHealth_ / maxHealth), hh, Color{255, 230, 230, 255});
    r.drawRect(hx, hy, static_cast<int>(hw * health / maxHealth), hh, Color{200, 24, 36, 255});
    std::snprintf(buf, sizeof buf, "%d / %d", static_cast<int>(std::ceil(health)), static_cast<int>(maxHealth));
    r.drawText(buf, hx + 8, hy + 2, 18, Color{255, 255, 255, 255});
    if (demons.empty()) std::snprintf(buf, sizeof buf, "Souls %d", soulsCollected);
    else std::snprintf(buf, sizeof buf, "Souls %d      Demons left %d", soulsCollected, demonsAlive());
    r.drawText(buf, 20, 50, 26, Color{235, 245, 255, 255});
    if (dead()) r.drawText("Grim was dragged under... back to the start.", w / 2 - 300, h / 2 - 60, 30, Color{255, 120, 120, 255});
    if (godMode) r.drawText("GOD MODE (F2)", hx + hw + 16, hy + 2, 18, Color{255, 230, 120, 255});
    if (!haraWithGrim) r.drawText("HARA OFF (F3)", hx + hw + 16, hy + 22, 18, Color{255, 230, 120, 255});
    if (comboTextTimer_ > 0 && !comboText_.empty())
        r.drawText(comboText_, r.screenWidth() - 20 - 14 * static_cast<int>(comboText_.size()), 16, 26,
                   Color{255, 215, 140, 255});
    r.drawText(gamepadHints_
                   ? "Move: left stick   Camera: right stick   Jump: A (twice to double jump)   Light: X   Heavy: Y"
                     "   Dodge roll: B   Hara's fireball: RT   Use: LB   Restart: Start"
                   : "Move: WASD   Look: mouse   Jump: Space (twice to double jump)   Light: left click / J"
                     "   Heavy: right click / K   Dodge roll: Shift   Fireball: E / middle click   Use: F   Restart: R   Free mouse: Tab",
               20, h - 30, 16, Color{210, 210, 225, 255});
    // Horde mode.
    auto centred = [&](const std::string& text, int y, int size, Color c) {
        r.drawText(text, w / 2 - static_cast<int>(text.size()) * size * 27 / 100, y, size, c);
    };
    if (hordeRunning()) {
        std::snprintf(buf, sizeof buf, "HORDE   Round %d / %d   Enemies left %d", hordeRound_, hordeRules.rounds, hordeLeft());
        centred(buf, 16, 28, Color{255, 190, 150, 255});
        if (hordeState_ == HordeState::Break) {
            std::snprintf(buf, sizeof buf, "Round %d begins in %d", hordeRound_, static_cast<int>(std::ceil(hordeTimer_)));
            centred(buf, h / 2 - 120, 40, Color{255, 220, 170, 255});
        }
        if (hordeState_ == HordeState::Choice) {
            r.drawRect(w / 2 - 360, h / 2 - 110, 720, 190, Color{12, 8, 18, 225});
            std::snprintf(buf, sizeof buf, "Round %d cleared!", hordeRound_);
            centred(buf, h / 2 - 90, 40, Color{255, 220, 150, 255});
            std::snprintf(buf, sizeof buf, "%s  Keep fighting (to round %d)", gamepadHints_ ? "A:" : "Space:",
                          std::min(hordeRules.rounds, hordeRound_ + hordeRules.checkpoint));
            centred(buf, h / 2 - 25, 26, Color{230, 240, 255, 255});
            std::snprintf(buf, sizeof buf, "%s  End the horde (keep your %d souls)", gamepadHints_ ? "B:" : "Shift:",
                          soulsCollected - hordeSoulsAtStart_);
            centred(buf, h / 2 + 15, 26, Color{230, 240, 255, 255});
        }
    } else if (nearAltar() && !dead()) {
        centred(gamepadHints_ ? "LB: Begin the horde" : "F: Begin the horde", h / 2 + 90, 30, Color{215, 190, 255, 255});
        if (hordeBest_ > 0) {
            std::snprintf(buf, sizeof buf, "Best: round %d", hordeBest_);
            centred(buf, h / 2 + 126, 22, Color{200, 190, 220, 255});
        }
    }
    if (!hordeMessage_.empty()) centred(hordeMessage_, h / 2 - 170, 30, Color{255, 225, 160, 255});
    if (finished()) {
        std::snprintf(buf, sizeof buf, "Every demon is dead. %d souls for Death. Press R to play again.",
                      soulsCollected);
        r.drawText(buf, w / 2 - 400, h / 2 - 20, 30, Color{255, 235, 150, 255});
    }
    if (fade_ > 0) r.drawRect(0, 0, w, h, Color{0, 0, 0, static_cast<std::uint8_t>(255 * fade_)});
    if (!error_.empty()) r.drawText("DATA ERROR: " + error_, 20, 84, 20, Color{255, 110, 110, 255});
    if (debug_) {
        std::snprintf(buf, sizeof buf, "pos %.2f %.2f %.2f   vel %.2f %.2f %.2f   %s   anim %s", player.pos.x,
                      player.pos.y, player.pos.z, player.vel.x, player.vel.y, player.vel.z,
                      player.grounded ? "ground" : "air", heroAnim_.current().c_str());
        r.drawText(buf, 20, 110, 18, Color{255, 255, 255, 255});
    }
}
