#include "reaper_scene.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

using namespace eng;

namespace {
Vec3 vec(const DataLine& l, size_t i) { return {l.num(i), l.num(i + 1), l.num(i + 2)}; }
Color rgb(const DataLine& l, size_t i) {
    return {static_cast<std::uint8_t>(l.num(i, 200)), static_cast<std::uint8_t>(l.num(i + 1, 200)),
            static_cast<std::uint8_t>(l.num(i + 2, 200)), 255};
}

// The only list of level keywords. reload() handles each one, and
// levelProblem() (the check before a portal or an exit travels) asks this
// same function. A new keyword is added here and handled in reload(); a
// keyword added only in the parser is refused on travel.
bool levelKeyword(const std::string& k) {
    static const char* names[] = {
        "spawn", "sky", "box", "map", "ground", "collision", "demon",
        "portal", "exit", "arrive", "altar", "horde_spawn"
    };
    for (const char* name : names) if (k == name) return true;
    return false;
}
} // namespace

void GameTuning::load(const DataFile& file) {
    for (const DataLine& l : file.lines) {
        const std::string& k = l.key();
        float v = l.num(1);
        if (k == "demon_aggro_range") demonAggroRange = v;
        else if (k == "hunt_rush_range") huntRushRange = v;
        else if (k == "hunt_rush") huntRush = v;
        else if (k == "demon_touch_radius") demonTouchRadius = v;
        else if (k == "knockback") knockback = v;
        else if (k == "knockback_up") knockbackUp = v;
        else if (k == "soul_speed") soulSpeed = v;
        else if (k == "collect_radius") collectRadius = v;
        else if (k == "kill_plane_y") killPlaneY = v;
        else if (k == "grim_health") grimHealth = v;
        else if (k == "hurt_invulnerable") hurtInvulnerable = v;
        else if (k == "hurt_stun") hurtStun = v;
        else if (k == "respawn_delay") respawnDelay = v;
        else if (k == "demon_attack_cooldown") demonAttackCooldown = v;
        else if (k == "max_attackers") maxAttackers = static_cast<int>(v);
        else if (k == "max_ranged_attackers") maxRangedAttackers = static_cast<int>(v);
        else if (k == "demon_spacing") demonSpacing = v;
        else if (k == "roll_speed") rollSpeed = v;
        else if (k == "roll_time") rollTime = v;
        else if (k == "roll_safe_from") rollSafeFrom = v;
        else if (k == "roll_safe_to") rollSafeTo = v;
        else if (k == "roll_cooldown") rollCooldown = v;
        else if (k == "hit_stop") hitStop = v;
        else if (k == "hit_stop_deal") hitStopDeal = v;
        else if (k == "hara_perch") haraPerch = Vec3(l.num(1), l.num(2), l.num(3));
        else if (k == "hara_size") haraSize = v;
        else if (k == "hara_upright") haraUpright = v;
        else if (k == "hara_hop_height") haraHopHeight = v;
        else if (k == "fireball_speed") fireballSpeed = v;
        else if (k == "fireball_damage") fireballDamage = v;
        else if (k == "fireball_cooldown") fireballCooldown = v;
        else if (k == "fireball_delay") fireballDelay = v;
        else if (k == "fireball_life") fireballLife = v;
        else if (k == "fireball_radius") fireballRadius = v;
        else if (k == "fireball_range") fireballRange = v;
        else if (k == "fireball_aim_cone") fireballAimCone = v;
        else if (k == "fireball_homing") fireballHoming = v;
    }
}

int ReaperScene::demonTypeIndex(const std::string& name) const {
    for (size_t i = 0; i < demonTypes.size(); ++i)
        if (demonTypes[i].name == name) return static_cast<int>(i);
    return -1;
}

int AttackSet::find(const std::string& name) const {
    for (size_t i = 0; i < attacks.size(); ++i)
        if (attacks[i].name == name) return static_cast<int>(i);
    return -1;
}

bool AttackSet::load(const DataFile& file, std::string* error) {
    *this = AttackSet();
    auto fail = [&](const DataLine& l, const std::string& msg) {
        if (error) *error = l.where() + ": " + msg;
        return false;
    };
    auto kind = [](const std::string& k) { return k == "light" ? 0 : (k == "heavy" ? 1 : -1); };
    for (const DataLine& l : file.lines) {
        const std::string& k = l.key();
        if (k == "attack") {
            if (l.size() < 12) return fail(l, "attack needs: name animation time hit_from hit_to next_from damage reach arc lunge launch");
            AttackDef a;
            a.name = l.str(1);
            a.anim = l.str(2);
            a.time = std::fmax(0.05f, l.num(3));
            a.hitFrom = l.num(4);
            a.hitTo = l.num(5);
            a.nextFrom = l.num(6);
            a.damage = static_cast<int>(l.num(7));
            a.reach = l.num(8);
            a.arc = l.num(9);
            a.lunge = l.num(10);
            a.launch = l.num(11);
            if (find(a.name) >= 0) return fail(l, "duplicate attack '" + a.name + "'");
            attacks.push_back(a);
            next.push_back({-1, -1});
        } else if (k == "start") {
            int kd = kind(l.str(1)), a = find(l.str(2));
            if (kd < 0) return fail(l, "start needs light or heavy");
            if (a < 0) return fail(l, "unknown attack '" + l.str(2) + "'");
            start[kd] = a;
        } else if (k == "combo") {
            int from = find(l.str(1)), kd = kind(l.str(2)), to = find(l.str(3));
            if (from < 0) return fail(l, "unknown attack '" + l.str(1) + "'");
            if (kd < 0) return fail(l, "combo needs light or heavy");
            if (to < 0) return fail(l, "unknown attack '" + l.str(3) + "'");
            next[from][kd] = to;
        } else if (k == "combo_window") {
            comboWindow = l.num(1);
        } else {
            return fail(l, "unknown keyword '" + k + "'");
        }
    }
    return true;
}

ReaperScene::ReaperScene(std::string assetsDir, std::string levelFile)
    : assetsDir_(std::move(assetsDir)), levelOverride_(std::move(levelFile)) {
    reload();
}

RigModel* ReaperScene::model(const std::string& file) {
    RigModel& m = models_[file];
    std::string err;
    if (!m.load(path(file), &err)) {
        if (error_.empty()) error_ = err;
        return nullptr;
    }
    for (const std::string& f : m.files()) watchers_.emplace_back(f);
    return &m;
}

void ReaperScene::watchFiles() {
    watchers_.clear();
    std::vector<std::string> files = {path(levelFile_), path("tuning.txt"), path("attacks.txt"), path("demons.txt")};
    if (altarSet_) files.push_back(path("horde.txt"));
    if (!collisionFile_.empty()) files.push_back(path(collisionFile_));
    if (!groundFile_.empty()) files.push_back(path(groundFile_));
    for (const auto* m : {&hero_, &demonModel_, &hara_})
        files.insert(files.end(), m->files().begin(), m->files().end());
    for (const std::string& f : files) watchers_.emplace_back(f);
}

bool ReaperScene::reload() {
    error_.clear();
    DataFile level, tune;
    if (!tune.load(path("tuning.txt"))) error_ = "cannot open " + path("tuning.txt");
    // Which level: the one asked for, else the one tuning.txt names.
    levelFile_ = "level1.txt";
    for (const DataLine& l : tune.lines)
        if (l.key() == "level" && !l.str(1).empty()) levelFile_ = l.str(1);
    if (!levelOverride_.empty()) levelFile_ = levelOverride_;
    if (!level.load(path(levelFile_)) && error_.empty()) error_ = "cannot open " + path(levelFile_);

    DataFile attackFile;
    std::string attackError;
    if (!attackFile.load(path("attacks.txt")) && error_.empty()) error_ = "cannot open " + path("attacks.txt");
    if (!attacks.load(attackFile, &attackError) && error_.empty()) error_ = attackError;

    charTuning = CharacterTuning();
    charTuning.load(tune);
    tuning = GameTuning();
    tuning.load(tune);

    std::string rigError;
    if (!hero_.load(path("grim.txt"), &rigError) && error_.empty()) error_ = rigError;
    if (!demonModel_.load(path("demon.txt"), &rigError) && error_.empty()) error_ = rigError;
    if (!hara_.load(path("hara/hara.txt"), &rigError) && error_.empty()) error_ = rigError;
    heroAnim_.setRig(&hero_.rig);
    haraAnim_.setRig(&hara_.rig);
    haraAnim_.play("perch", true);
    torsoPart_ = hero_.rig.findPart("torso");
    muzzlePart_ = hara_.rig.findPart("hara_muzzle");
    // Points spread over the scythe (whichever one he carries), for Hara to dodge.
    scythePoints_.clear();
    int scythe = hero_.rig.findPart("scythe");
    auto onScythe = [&](int p) {
        for (; p >= 0; p = hero_.rig.parts[p].parent) if (p == scythe) return true;
        return false;
    };
    for (const MeshData& m : hero_.meshes()) {
        int p = hero_.rig.findPart(m.name);
        if (p < 0 || !onScythe(p)) continue;
        size_t n = m.vertexCount(), step = std::max<size_t>(1, n / 40);
        for (size_t v = 0; v < n; v += step)
            scythePoints_.push_back({p, Vec3(m.positions[v * 3], m.positions[v * 3 + 1], m.positions[v * 3 + 2])});
    }
    for (size_t p = 0; p < hero_.rig.parts.size(); ++p) {   // a scythe built from shapes
        const PartDef& d = hero_.rig.parts[p];
        if (!d.visible || !onScythe(static_cast<int>(p))) continue;
        for (float y : {-0.5f, -0.25f, 0.0f, 0.25f, 0.5f}) scythePoints_.push_back({static_cast<int>(p), Vec3(0, y, 0)});
    }
    // Where the torso joint sits on a standing Grim: his bones' rest offsets added up.
    restTorso_ = Vec3(0, 1, 0);
    if (torsoPart_ >= 0) {
        restTorso_ = Vec3();
        for (int p = torsoPart_; p >= 0; p = hero_.rig.parts[p].parent) restTorso_ = restTorso_ + hero_.rig.parts[p].restPos;
    }
    watchFiles();

    // Demon types, each with the demon model recoloured.
    demonTypes.clear();
    DataFile typeFile;
    if (!typeFile.load(path("demons.txt")) && error_.empty()) error_ = "cannot open " + path("demons.txt");
    for (const DataLine& l : typeFile.lines) {
        if (l.key() != "type" || l.size() < 15) {
            if (error_.empty()) error_ = l.where() + ": expected: type name health damage speed size body(r g b) wings(r g b) eyes(r g b)";
            continue;
        }
        DemonType t;
        t.name = l.str(1);
        t.health = std::max(1, static_cast<int>(l.num(2)));
        t.damage = l.num(3);
        t.speed = l.num(4);
        t.size = std::fmax(0.2f, l.num(5));
        t.body = rgb(l, 6);
        t.wings = rgb(l, 9);
        t.eyes = rgb(l, 12);
        // name=value settings after the colours.
        for (size_t k = 15; k < l.size(); ++k) {
            std::string tok = l.str(k);
            size_t eq = tok.find('=');
            if (eq == std::string::npos) {
                if (error_.empty()) error_ = l.where() + ": expected name=value, got '" + tok + "'";
                continue;
            }
            std::string key = tok.substr(0, eq), val = tok.substr(eq + 1);
            float f = static_cast<float>(std::atof(val.c_str()));
            if (key == "model") t.model = val;
            else if (key == "attack") { t.swoop = val == "swoop"; t.ranged = val == "ranged"; }
            else if (key == "keep") t.keep = f;
            else if (key == "aim") t.aim = f;
            else if (key == "shot_speed") t.shotSpeed = f;
            else if (key == "shot_life") t.shotLife = f;
            else if (key == "shot_radius") t.shotRadius = f;
            else if (key == "shot_cooldown") t.shotCooldown = f;
            else if (key == "shot_size") t.shotSize = f;
            else if (key == "projectile") t.projectile = val;
            else if (key == "windup") t.windup = f;
            else if (key == "lunge_speed") t.lungeSpeed = f;
            else if (key == "lunge_time") t.lungeTime = f;
            else if (key == "range") t.range = f;
            else if (key == "hover") t.hover = f;
            else if (key == "recover") t.recover = f;
            else if (key == "bite") t.biteRadius = f;
            else if (key == "ground") t.ground = f != 0;
            else if (key == "middle") t.middle = f;
            else if (key == "hop") t.hop = f;
            else if (key == "sense") t.sense = f;
            else if (key == "behind") t.behind = f != 0;
            else if (key == "sneak") t.sneak = f;
            else if (key == "breath") t.breath = f;
            else if (key == "breath_range") t.breathRange = f;
            else if (key == "breath_cone") t.breathCone = f;
            else if (key == "slash_range") t.slashRange = f;
            else if (key == "slash_damage") t.slashDamage = f;
            else if (key == "slash_windup") t.slashWindup = f;
            else if (key == "slash_time") t.slashTime = f;
            else if (key == "charge_shots") t.chargeShots = static_cast<int>(f);
            else if (key == "charge_shot_at") t.chargeShotAt = f;
            else if (key == "charge_shot_spread") t.chargeShotSpread = f;
            else if (key == "charge_shot_damage") t.chargeShotDamage = f;
            else if (key == "melee_range") t.meleeRange = f;
            else if (key == "spit_at") t.spitAt = f;
            else if (error_.empty()) error_ = l.where() + ": unknown setting '" + key + "'";
        }
        demonTypes.push_back(t);
    }
    if (demonTypes.empty()) { DemonType t; t.name = "imp"; demonTypes.push_back(t); }
    // Projectile models, one per file however many kinds share it.
    projectileModels_.clear();
    std::vector<std::string> projectileFiles;
    for (DemonType& t : demonTypes) {
        t.projectileModel = -1;
        if (t.projectile.empty()) continue;
        auto it = std::find(projectileFiles.begin(), projectileFiles.end(), t.projectile);
        if (it != projectileFiles.end()) { t.projectileModel = static_cast<int>(it - projectileFiles.begin()); continue; }
        RigModel* pm = model(t.projectile);
        if (!pm) continue;
        projectileModels_.push_back(pm);
        projectileFiles.push_back(t.projectile);
        t.projectileModel = static_cast<int>(projectileModels_.size()) - 1;
    }
    projectileAnims_.assign(projectileModels_.size(), Animator());
    for (size_t i = 0; i < projectileModels_.size(); ++i) {
        projectileAnims_[i].setRig(&projectileModels_[i]->rig);
        projectileAnims_[i].play("spin");
    }
    // Each kind's model: its own file, or the stand-in demon recoloured.
    standIns_.assign(demonTypes.size(), demonModel_);   // shapes only, nothing on the graphics card
    typeModels_.assign(demonTypes.size(), nullptr);
    for (size_t i = 0; i < demonTypes.size(); ++i) {
        if (!demonTypes[i].model.empty()) typeModels_[i] = model(demonTypes[i].model);
        if (typeModels_[i]) continue;
        for (PartDef& part : standIns_[i].rig.parts) {
            if (part.name == "body") part.color = demonTypes[i].body;
            else if (part.name.rfind("wing", 0) == 0) part.color = demonTypes[i].wings;
            else if (part.name.rfind("eye", 0) == 0) part.color = demonTypes[i].eyes;
        }
        typeModels_[i] = &standIns_[i];
    }

    levelBoxes_.clear();
    world.boxes.clear();
    world.solids.clear();
    mapModel_ = nullptr;
    collisionFile_.clear();
    groundFile_.clear();
    world.ground = Heightfield();
    portals_.clear();
    exits_.clear();
    arrivals_.clear();
    altarSet_ = false;
    hordeSpawns_.clear();
    hordeQueue_.clear();
    hordeState_ = HordeState::Off;
    hordeRound_ = 0;
    hordeTimer_ = 0;
    demons.clear();
    for (const DataLine& l : level.lines) {
        const std::string& k = l.key();
        if (k == "spawn") {
            spawn_ = vec(l, 1);
            spawnFacing_ = l.tokens.size() > 4 ? radians(l.num(4)) : -1000.0f;
        }
        else if (k == "sky") sky_ = rgb(l, 1);
        else if (k == "box") {
            AABB b{vec(l, 1), vec(l, 4) * 0.5f};
            levelBoxes_.push_back({b, rgb(l, 7)});
            world.boxes.push_back(b);
        } else if (k == "map") {
            // The level's look: a model drawn where it was made (no bones move).
            mapModel_ = model(l.str(1));
            if (mapModel_) mapAnim_.setRig(&mapModel_->rig);
        } else if (k == "ground") {
            // What is solid, for a map with no collision mesh: a height map
            // from tools/blend_heightfield.py.
            groundFile_ = l.str(1);
            std::string err;
            if (!world.loadHeightfield(path(groundFile_), &err) && error_.empty()) error_ = err;
        } else if (k == "portal" || k == "exit") {
            // portal / exit: x y z radius LEVEL. Walking into it loads that
            // level file. The file on the line decides where it goes.
            Portal p;
            p.at = vec(l, 1);
            p.radius = l.num(4, 1.5f);
            p.level = l.str(5);
            if (p.level.empty()) {
                if (error_.empty()) error_ = l.where() + ": " + k + " needs x y z radius LEVEL";
            } else if (k == "portal") {
                portals_.push_back(p);
            } else {
                exits_.push_back(p);
            }
        } else if (k == "arrive") {
            // arrive FROM x y z [facing]: where Grim appears coming from that level.
            Arrival a;
            a.from = l.str(1);
            a.at = vec(l, 2);
            a.facing = radians(l.num(5, 0));
            arrivals_.push_back(a);
        } else if (k == "altar") {
            // The horde altar (a stand-in made of blocks until its model comes):
            // where it stands on the floor. It is solid.
            altar_ = vec(l, 1);
            altarSet_ = true;
            world.boxes.push_back(AABB{altar_ + Vec3(0, 0.6f, 0), Vec3(0.7f, 0.6f, 0.5f)});
        } else if (k == "horde_spawn") {
            hordeSpawns_.push_back(vec(l, 1));   // where horde enemies come in (on the floor)
        } else if (k == "collision") {
            // What is solid: upright solids from tools/blend_collision.py.
            collisionFile_ = l.str(1);
            std::string err;
            if (!world.loadSolids(path(collisionFile_), &err) && error_.empty()) error_ = err;
        } else if (k == "demon") {
            // demon <type> x y z [souls], or the older demon x y z [souls] [hits]
            Demon d;
            int type = demonTypeIndex(l.str(1));
            if (type >= 0) {
                d.type = type;
                d.home = vec(l, 2);
                d.souls = std::max(1, static_cast<int>(l.num(5, 1)));
                d.maxHp = demonTypes[type].health;
            } else {
                d.type = 0;
                d.home = vec(l, 1);
                d.souls = std::max(1, static_cast<int>(l.num(4, 1)));
                d.maxHp = std::max(1, static_cast<int>(l.num(5, static_cast<float>(demonTypes[0].health))));
                if (!(l.str(1).size() && (std::isdigit(static_cast<unsigned char>(l.str(1)[0])) || l.str(1)[0] == '-')) && error_.empty())
                    error_ = l.where() + ": unknown demon type '" + l.str(1) + "'";
            }
            demons.push_back(d);
        } else if (!levelKeyword(k)) {
            if (error_.empty())
                error_ = levelFile_ + " line " + std::to_string(l.lineNumber) + ": unknown keyword '" + k + "'";
        } else if (error_.empty()) {
            // On the list, but no branch above handled it.
            error_ = levelFile_ + " line " + std::to_string(l.lineNumber) + ": unhandled keyword '" + k + "'";
        }
    }
    levelDemons_ = static_cast<int>(demons.size());
    // Horde rules, for a level with an altar.
    hordeRules = HordeRules();
    if (altarSet_) {
        DataFile hf;
        if (!hf.load(path("horde.txt"))) {
            if (error_.empty()) error_ = "cannot open " + path("horde.txt");
        } else {
            for (const DataLine& l : hf.lines) {
                const std::string& k = l.key();
                if (k == "rounds") hordeRules.rounds = std::max(1, static_cast<int>(l.num(1)));
                else if (k == "checkpoint") hordeRules.checkpoint = std::max(0, static_cast<int>(l.num(1)));
                else if (k == "break") hordeRules.breakTime = l.num(1);
                else if (k == "first_break") hordeRules.firstBreak = l.num(1);
                else if (k == "spawn_gap") hordeRules.spawnGap = l.num(1);
                else if (k == "max_alive") hordeRules.maxAlive = std::max(1, static_cast<int>(l.num(1)));
                else if (k == "health_up") hordeRules.healthUp = l.num(1);
                else if (k == "damage_up") hordeRules.damageUp = l.num(1);
                else if (k == "boss_health") hordeRules.bossHealth = l.num(1);
                else if (k == "spawn_distance") hordeRules.spawnDistance = l.num(1);
                else if (k == "enemy" || k == "boss") {
                    HordeKind hk;
                    hk.type = demonTypeIndex(l.str(1));
                    hk.from = std::max(1, static_cast<int>(l.num(2, 1)));
                    hk.count = l.num(3, 1);
                    hk.perRound = l.num(4, 0);
                    hk.souls = std::max(1, static_cast<int>(l.num(5, 1)));
                    hk.boss = k == "boss";
                    if (hk.type < 0) {
                        if (error_.empty()) error_ = l.where() + ": unknown demon type '" + l.str(1) + "'";
                    } else {
                        hordeRules.kinds.push_back(hk);
                    }
                } else if (error_.empty()) {
                    error_ = l.where() + ": unknown keyword '" + k + "'";
                }
            }
        }
        if (hordeSpawns_.empty() && error_.empty()) error_ = levelFile_ + ": an altar needs horde_spawn lines";
    }
    // Animators point at the rig, so set them after the demon list stops growing.
    for (Demon& d : demons) {
        d.anim.setRig(&typeModels_[d.type]->rig);
        d.anim.play("fly");
    }
    restart();
    return error_.empty();
}

void ReaperScene::restart() {
    if (hordeRunning()) clearHorde();
    hordeMessage_.clear();
    hordeMessageTimer_ = 0;
    player.teleport(spawn_);
    if (spawnFacing_ > -999.0f) {
        player.facing = spawnFacing_;
        camera.yaw = wrapAngle(spawnFacing_ + PI);   // behind him
    }
    prevPos_ = spawn_;
    cameraYSet_ = false;
    flip_ = 1.0f;
    current_ = last_ = -1;
    attackClock_ = 0;
    sinceAttack_ = 99;
    buffered_ = Press::None;
    comboText_.clear();
    soulsCollected = 0;
    souls.clear();
    for (Demon& d : demons) {
        d.pos = d.prevPos = d.home;
        d.hp = d.maxHp;
        d.alive = true;
        d.stun = 0;
        d.mode = Demon::Mode::Chase;
        d.modeTimer = 0;
        d.engaged = -1;
        d.cooldown = d.flash = d.barTimer = 0;
    }
    maxHealth = health = shownHealth_ = tuning.grimHealth;
    rollClock_ = -1;
    rollCooldown_ = invulnerable_ = hurtTimer_ = deadTimer_ = landTimer_ = 0;
    hitStop_ = shake_ = flash_ = 0;
    pendingPress_ = rollBuffered_ = Press::None;
    pendingDodge_ = false;
    damageNumbers.clear();
    particles.clear();
    fireballs.clear();
    enemyShots.clear();
    haraYaw_ = haraAimTimer_ = fireCooldown_ = 0;
    haraHop_ = shotDelay_ = -1;
    haraBusy_ = 0;
    pendingFire_ = false;
    haraAnim_.play("perch", true);
    hitThisSwing_.assign(demons.size(), false);
    travelArmed_ = false;
}

void ReaperScene::goToLevel(const std::string& file) {
    if (travelTo_.empty()) travelTo_ = file;
}

std::string ReaperScene::levelProblem(const std::string& file) const {
    if (file.empty()) return "no level to load";
    DataFile level;
    if (!level.load(path(file))) return "cannot open " + path(file);
    if (!level.error.empty()) return level.error;
    for (const DataLine& l : level.lines) {
        const std::string& k = l.key();
        if (!levelKeyword(k))
            return file + " line " + std::to_string(l.lineNumber) + ": unknown keyword '" + k + "'";
        if ((k == "portal" || k == "exit") && l.str(5).empty())
            return file + " line " + std::to_string(l.lineNumber) + ": " + k + " needs x y z radius LEVEL";
        if (k == "map" || k == "ground" || k == "collision") {
            std::error_code ec;
            if (l.str(1).empty() || !std::filesystem::exists(path(l.str(1)), ec) || ec)
                return file + " line " + std::to_string(l.lineNumber) + ": cannot open " + l.str(1);
        }
        if (k == "demon") {
            const std::string& name = l.str(1);
            bool numeric = !name.empty() && (std::isdigit(static_cast<unsigned char>(name[0])) || name[0] == '-' ||
                                             name[0] == '+');
            if (!numeric && demonTypeIndex(name) < 0)
                return file + " line " + std::to_string(l.lineNumber) + ": unknown demon type '" + name + "'";
        }
    }
    return "";
}

void ReaperScene::settleTravel() {
    // This step already snapshotted the level he is leaving. Drawing at alpha
    // 0 shows that snapshot, so take a new one or the fade-in starts on a
    // frame of the old place, facing, and pose.
    prevPos_ = player.pos;
    snapshot();
    camReach_ = 1;
}

void ReaperScene::finishTravel() {
    std::string dest = travelTo_;
    travelTo_.clear();
    // He has to walk out and back in if this target is no good, and a spawn
    // that sits inside the next level's exit must not chain on its own.
    travelArmed_ = false;
    std::string problem = levelProblem(dest);
    if (!problem.empty()) {
        error_ = problem;
        return;
    }
    std::string from = levelFile_;
    int souls = soulsCollected;
    float hp = health;
    levelOverride_ = dest;
    reload();
    watchFiles();
    soulsCollected = souls;          // his souls go with him...
    health = shownHealth_ = std::fmin(maxHealth, std::fmax(hp, 1.0f));   // ...and so do his wounds
    for (const Arrival& a : arrivals_)
        if (a.from == from) {
            player.teleport(a.at);
            player.facing = a.facing;
            camera.yaw = wrapAngle(a.facing + PI);
            break;
        }
    settleTravel();
}

bool ReaperScene::swapSettled() const {
    if (length(prevPos_ - player.pos) > 1e-3f) return false;
    if (std::fabs(wrapAngle(player.facing - prevFacing_)) > 1e-3f) return false;
    if (!heroAnim_.poseSettled() || !haraAnim_.poseSettled()) return false;
    if (mapModel_ && !mapAnim_.poseSettled()) return false;
    for (const Demon& d : demons) {
        if (length(d.prevPos - d.pos) > 1e-3f) return false;
        if (std::fabs(wrapAngle(d.facing - d.prevFacing)) > 1e-3f) return false;
        if (!d.anim.poseSettled()) return false;
    }
    for (const Soul& s : souls)
        if (length(s.prev - s.pos) > 1e-3f) return false;
    for (const Fireball& f : fireballs)
        if (length(f.prev - f.pos) > 1e-3f) return false;
    for (const EnemyShot& s : enemyShots)
        if (length(s.prev - s.pos) > 1e-3f) return false;
    return true;
}

void ReaperScene::reloadKeepingDemons() {
    for (Demon& d : demons) {
        d.anim.setRig(&typeModels_[d.type]->rig);
        d.anim.play("fly");
        d.maxHp = d.hp = demonTypes[d.type].health;
    }
}

void ReaperScene::respawn() {
    player.teleport(spawn_);
    if (spawnFacing_ > -999.0f) {
        player.facing = spawnFacing_;
        camera.yaw = wrapAngle(spawnFacing_ + PI);
    }
    prevPos_ = spawn_;
    cameraYSet_ = false;
    health = shownHealth_ = maxHealth;
    invulnerable_ = 1.5f;
    deadTimer_ = hurtTimer_ = 0;
    current_ = -1;
    rollClock_ = -1;
    enemyShots.clear();        // nothing already in the air hits him as he appears
    fireballs.clear();
    haraHop_ = shotDelay_ = -1;
    haraBusy_ = 0;
    haraAnim_.play("perch", true);
}

bool ReaperScene::invulnerable() const {
    if (godMode || dead() || invulnerable_ > 0) return true;
    if (rolling()) {
        float u = rollClock_ / std::fmax(0.05f, tuning.rollTime);
        return u >= tuning.rollSafeFrom && u <= tuning.rollSafeTo;
    }
    return false;
}

bool ReaperScene::hurtGrim(float amount, const Vec3& from) {
    if (invulnerable() || amount <= 0) return false;
    health = std::fmax(0.0f, health - amount);
    invulnerable_ = tuning.hurtInvulnerable;
    hurtTimer_ = tuning.hurtStun;
    current_ = -1;                       // a hit interrupts an attack...
    buffered_ = Press::None;
    rollClock_ = -1;                     // ...or a roll
    Vec3 flat(player.pos.x - from.x, 0, player.pos.z - from.z);
    float fl = length(flat);
    Vec3 away = fl > 0.01f ? flat * (1.0f / fl) : Vec3(-std::sin(player.facing), 0, -std::cos(player.facing));
    player.vel = away * tuning.knockback + Vec3(0, tuning.knockbackUp, 0);
    player.grounded = false;
    if (haraHop_ < 0) haraPlayOnce("flinch");

    // The red splash: a burst from his chest, thrown away from the blow, and a
    // few heavier drops that fall.
    Vec3 chest = player.pos + Vec3(0, 0.35f, 0);
    Burst splash;
    splash.at = chest;
    splash.count = 34;
    splash.direction = away + Vec3(0, 0.6f, 0);
    splash.spread = 0.75f;
    splash.speedMin = 2.5f;
    splash.speedMax = 7.5f;
    splash.sizeMin = 0.05f;
    splash.sizeMax = 0.16f;
    splash.lifeMin = 0.35f;
    splash.lifeMax = 0.8f;
    splash.color = {230, 20, 30, 255};
    splash.color2 = {120, 0, 12, 255};
    splash.gravity = 14.0f;
    splash.drag = 1.2f;
    particles.burst(splash);
    Burst drops = splash;
    drops.count = 8;
    drops.sizeMin = 0.14f;
    drops.sizeMax = 0.24f;
    drops.speedMin = 1.5f;
    drops.speedMax = 4.0f;
    drops.lifeMin = 0.6f;
    drops.lifeMax = 1.0f;
    drops.gravity = 18.0f;
    particles.burst(drops);

    flash_ = 1.0f;
    shake_ = 0.35f;
    hitStop_ = tuning.hitStop;
    char buf[32];
    std::snprintf(buf, sizeof buf, "-%d", static_cast<int>(std::round(amount)));
    damageNumbers.push_back({chest + Vec3(0, 1.0f, 0), buf, Color{255, 70, 70, 255}, 0, 34});

    if (health <= 0) {
        deadTimer_ = tuning.respawnDelay;
        Burst big = splash;
        big.count = 70;
        big.spread = 1.0f;
        big.speedMax = 9.0f;
        particles.burst(big);
        shake_ = 0.6f;
    }
    return true;
}

int ReaperScene::demonsAlive() const {
    int n = 0;
    for (const Demon& d : demons) if (d.alive) ++n;
    return n;
}

void ReaperScene::frameUpdate(Engine&, float frameDt, const Input& in) {
    frameDt_ = frameDt;
    gamepadHints_ = in.usingGamepad;
    camera.look(in.lookX, in.lookY);

    // Pick up edits to the data files while the game is running.
    watchTimer_ += frameDt;
    if (watchTimer_ > 0.5f) {
        watchTimer_ = 0;
        bool any = false;
        for (FileWatcher& w : watchers_) any = w.changed() || any;
        if (any) reload();
    }
}

void ReaperScene::snapshot() {
    prevFacing_ = player.facing;
    heroAnim_.snapshot();
    haraAnim_.snapshot();
    for (Demon& d : demons) {
        d.prevPos = d.pos;
        d.prevFacing = d.facing;
        d.anim.snapshot();
    }
    for (Soul& s : souls) s.prev = s.pos;
    for (Fireball& f : fireballs) f.prev = f.pos;
    for (EnemyShot& s : enemyShots) s.prev = s.pos;
}

void ReaperScene::fixedUpdate(Engine&, float dt, const Input& in) {
    clock_ += dt;
    snapshot();
    if (in.restartPressed) restart();
    if (in.debugPressed) debug_ = !debug_;
    if (in.godPressed) godMode = !godMode;
    if (in.sidekickPressed) haraWithGrim = !haraWithGrim;
    // Travelling: fade out, change level, fade in. The world waits meanwhile.
    if (!travelTo_.empty()) {
        fade_ = std::fmin(1.0f, fade_ + dt / 0.35f);
        prevPos_ = player.pos;
        if (fade_ >= 1.0f) finishTravel();
        return;
    }
    if (fade_ > 0) fade_ = std::fmax(0.0f, fade_ - dt / 0.35f);
    // Between horde checkpoints the game waits for the choice: A keeps
    // going, B ends the horde.
    if (hordeState_ == HordeState::Choice) {
        if (in.jumpPressed) hordeChoice(true);
        else if (in.dodgePressed) hordeChoice(false);
        prevPos_ = player.pos;
        return;
    }
    Press press = in.heavyPressed ? Press::Heavy : (in.attackPressed ? Press::Light : Press::None);

    // Effects keep moving through an impact freeze; the action does not.
    particles.update(dt);
    for (DamageNumber& n : damageNumbers) {
        n.age += dt;
        n.pos.y += 0.9f * dt;
    }
    damageNumbers.erase(std::remove_if(damageNumbers.begin(), damageNumbers.end(),
                                       [](const DamageNumber& n) { return n.age > 0.9f; }), damageNumbers.end());
    shake_ = std::fmax(0.0f, shake_ - dt);
    flash_ = std::fmax(0.0f, flash_ - dt / 0.45f);
    shownHealth_ = health < shownHealth_ ? std::fmax(health, shownHealth_ - 40.0f * dt) : health;
    if (hitStop_ > 0) {
        hitStop_ -= dt;
        if (press != Press::None) pendingPress_ = press;   // do not lose presses made during it
        if (in.dodgePressed) pendingDodge_ = true;
        if (in.firePressed) pendingFire_ = true;
        prevPos_ = player.pos;
        return;
    }
    if (pendingPress_ != Press::None && press == Press::None) press = pendingPress_;
    bool dodge = in.dodgePressed || pendingDodge_;
    bool fire = in.firePressed || pendingFire_;
    pendingPress_ = Press::None;
    pendingDodge_ = false;
    pendingFire_ = false;
    updateFireballs(dt);
    updateEnemyShots(dt);

    if (invulnerable_ > 0) invulnerable_ -= dt;
    if (hurtTimer_ > 0) hurtTimer_ -= dt;
    if (rollCooldown_ > 0) rollCooldown_ -= dt;
    if (dead()) {
        deadTimer_ -= dt;
        if (deadTimer_ <= 0) respawn();
        prevPos_ = player.pos;
        updateDemons(dt);
        updateHara(dt, false, false);
        updateHorde(dt);
        return;
    }
    if (in.interactPressed && nearAltar() && !hordeRunning()) startHorde();
    // Walk-in triggers. 2.5 m of slack up and down so a marker at his feet
    // or his chest both count, and a jump through one still catches.
    auto inside = [](const Portal& p, const Vec3& pos) {
        float dx = pos.x - p.at.x, dz = pos.z - p.at.z;
        return std::sqrt(dx * dx + dz * dz) < p.radius && std::fabs(pos.y - p.at.y) < 2.5f;
    };
    const Portal* exitHit = nullptr;
    const Portal* portalHit = nullptr;
    for (const Portal& p : exits_)
        if (inside(p, player.pos)) { exitHit = &p; break; }
    for (const Portal& p : portals_)
        if (inside(p, player.pos)) { portalHit = &p; break; }
    if (!exitHit && !portalHit) travelArmed_ = true;
    else if (travelArmed_) {
        // An exit leaves the stage even during a horde: the fight belongs to
        // the stage. A portal does not, so training is not walked out of.
        if (exitHit) goToLevel(exitHit->level);
        else if (!hordeRunning()) goToLevel(portalHit->level);
    }

    // Movement is relative to where the camera is looking.
    prevPos_ = player.pos;
    Vec3 dir = camera.right() * in.moveX + camera.forward() * in.moveY;
    moveWish_ = dir;

    // Dodge roll: from standing, running, or the tail end of an attack.
    if (dodge && !rolling() && rollCooldown_ <= 0 && hurtTimer_ <= 0 && player.grounded) {
        const AttackDef* a = currentAttack();
        if (!a || attackClock_ / a->time >= a->hitTo) startRoll();
    }
    if (rolling()) {
        if (press != Press::None) rollBuffered_ = press;   // attack straight out of the roll
        press = Press::None;
    }
    if (hurtTimer_ > 0) press = Press::None;
    updateAttack(dt, press);

    CharacterInput ci;
    ci.moveX = dir.x;
    ci.moveZ = dir.z;
    ci.jumpPressed = in.jumpPressed;
    ci.jumpHeld = in.jumpHeld;
    if (const AttackDef* a = currentAttack()) {
        // Attacks plant Grim: he only steps forward at the start of each one.
        float progress = attackClock_ / a->time;
        float step = progress < 0.4f ? a->lunge / std::fmax(0.1f, charTuning.runSpeed) : 0.0f;
        ci.moveX = std::sin(player.facing) * step;
        ci.moveZ = std::cos(player.facing) * step;
        if (player.grounded) ci.jumpPressed = false;
    }
    if (rolling()) {
        // Full speed until his feet are back on the floor, then easing off
        // as he opens out of the ball.
        float u = rollClock_ / tuning.rollTime;
        float k = u < 0.84f ? 1.0f : lerpf(1.0f, 0.7f, (u - 0.84f) / 0.16f);
        ci.moveX = rollDir_.x;
        ci.moveZ = rollDir_.z;
        ci.speed = tuning.rollSpeed * k;
        ci.accel = 400;
        ci.jumpPressed = false;
        rollClock_ += dt;
        if (rollClock_ >= tuning.rollTime) {
            rollClock_ = -1;
            rollCooldown_ = tuning.rollCooldown;
            landTimer_ = 0.16f;          // he comes up out of a crouch: the landing squash
            if (rollBuffered_ != Press::None) {
                Press p = rollBuffered_;
                rollBuffered_ = Press::None;
                startAttack(attacks.start[p == Press::Heavy ? 1 : 0]);
            }
        }
    }
    if (hurtTimer_ > 0) {
        ci.moveX = ci.moveZ = 0;
        ci.jumpPressed = false;
    }
    player.update(dt, ci, world, charTuning);
    if (player.justJumped || player.justDoubleJumped) jumpStarted_ = true;
    if (player.justLanded) landTimer_ = 0.16f;
    if (landTimer_ > 0) landTimer_ -= dt;
    if (player.pos.y < tuning.killPlaneY) {
        player.teleport(spawn_);
        prevPos_ = spawn_;
    }

    updateDemons(dt);
    updateHorde(dt);
    updateSouls(dt);

    // Animation follows what Grim is doing, most urgent first.
    float speed = length(Vec3(player.vel.x, 0, player.vel.z));
    if (player.justDoubleJumped) flip_ = 0;
    if (flip_ < 1.0f) flip_ = std::fmin(1.0f, flip_ + dt / 0.45f);
    if (player.grounded) flip_ = 1.0f;
    float animSpeed = 1.0f;
    auto stretchTo = [&](const char* anim, float time) {
        int a = hero_.rig.findAnim(anim);
        if (a >= 0) animSpeed = hero_.rig.anims[a].duration / std::fmax(0.05f, time);
    };
    if (hurtTimer_ > 0) {
        heroAnim_.play("hurt");
        stretchTo("hurt", tuning.hurtStun);
    } else if (rolling()) {
        heroAnim_.play("roll", rollClock_ < dt * 1.5f);
        stretchTo("roll", tuning.rollTime);
    } else if (const AttackDef* atk = currentAttack()) {
        heroAnim_.play(atk->anim, attackStarted_);
        attackStarted_ = false;
        stretchTo(atk->anim.c_str(), atk->time);   // fit the time in attacks.txt
    } else if (!player.grounded) {
        // Take-off plays through to its tuck; falling takes over once he drops.
        if (jumpStarted_) heroAnim_.play("jump", true);
        else if (player.vel.y < -1.0f) heroAnim_.play("fall");
    } else if (landTimer_ > 0) {
        heroAnim_.play("land", player.justLanded);
    } else if (speed > 0.5f) {
        heroAnim_.play("run");
        animSpeed = std::fmax(0.4f, speed / std::fmax(0.1f, charTuning.runSpeed));
    } else heroAnim_.play("idle");
    jumpStarted_ = false;
    heroAnim_.update(dt, animSpeed);
    updateHara(dt, fire, in.fireHeld);
}

void ReaperScene::startRoll() {
    rollClock_ = 0;
    current_ = -1;                // a roll cuts off the end of an attack
    buffered_ = Press::None;
    rollBuffered_ = Press::None;
    Vec3 dir = length(moveWish_) > 0.2f ? moveWish_ * (1.0f / length(moveWish_))
                                        : Vec3(std::sin(player.facing), 0, std::cos(player.facing));
    rollDir_ = dir;
    player.facing = std::atan2(dir.x, dir.z);
    // Hara hops off his shoulder for the roll and lands back on at the end.
    if (haraWithGrim) {
        haraHop_ = 0;
        haraBusy_ = 0;
        haraAnim_.play("hop", true);
    }
    Burst dust;
    dust.at = player.pos - Vec3(0, player.half.y - 0.05f, 0);
    dust.count = 10;
    dust.direction = Vec3(-dir.x, 0.5f, -dir.z);
    dust.spread = 0.6f;
    dust.speedMin = 1.0f;
    dust.speedMax = 2.5f;
    dust.sizeMin = 0.08f;
    dust.sizeMax = 0.16f;
    dust.lifeMin = 0.25f;
    dust.lifeMax = 0.5f;
    dust.color = {120, 120, 130, 255};
    dust.color2 = {80, 80, 92, 255};
    dust.gravity = 1.0f;
    dust.drag = 3.0f;
    particles.burst(dust);
}

void ReaperScene::startAttack(int index) {
    if (index < 0) return;
    bool chained = current_ >= 0 || sinceAttack_ <= attacks.comboWindow;
    last_ = current_ >= 0 ? current_ : last_;
    current_ = index;
    attackClock_ = 0;
    attackStarted_ = true;
    buffered_ = Press::None;
    hitThisSwing_.assign(demons.size(), false);
    const AttackDef& a = attacks.attacks[index];

    // Turn to face a demon so combos connect: with the stick held, the nearest
    // one roughly that way; with the stick let go, the nearest one in reach.
    bool steering = length(moveWish_) > 0.2f;
    Vec3 want = steering ? moveWish_ * (1.0f / length(moveWish_)) : Vec3(std::sin(player.facing), 0, std::cos(player.facing));
    int best = -1;
    float bestDist = a.reach + (steering ? 1.5f : 0.5f);
    for (size_t i = 0; i < demons.size(); ++i) {
        if (!demons[i].alive) continue;
        Vec3 to = demons[i].pos - player.pos;
        Vec3 flat(to.x, 0, to.z);
        float dist = length(flat);
        if (dist < 0.01f || dist > bestDist) continue;
        if (steering && dot(flat, want) / dist < -0.2f) continue;  // not the way he is pushing
        best = static_cast<int>(i);
        bestDist = dist;
    }
    if (best >= 0) {
        Vec3 to = demons[best].pos - player.pos;
        player.facing = std::atan2(to.x, to.z);
    } else if (steering) {
        player.facing = std::atan2(want.x, want.z);
    }

    // The on-screen combo trail.
    std::string word = (a.name.rfind("heavy", 0) == 0 || a.name == "light_heavy") ? "Heavy" : "Light";
    comboText_ = chained && !comboText_.empty() ? comboText_ + " > " + word : word;
    comboTextTimer_ = 1.2f;
}

void ReaperScene::updateAttack(float dt, Press press) {
    if (comboTextTimer_ > 0) comboTextTimer_ -= dt;
    int kind = press == Press::Light ? 0 : (press == Press::Heavy ? 1 : -1);

    if (current_ >= 0) {
        const AttackDef& a = attacks.attacks[current_];
        attackClock_ += dt;
        float progress = attackClock_ / a.time;
        // Presses during an attack are remembered (the latest wins), so the next
        // attack follows as soon as this one allows.
        if (kind >= 0 && progress >= 0.1f) buffered_ = press;
        int bk = buffered_ == Press::Light ? 0 : (buffered_ == Press::Heavy ? 1 : -1);
        if (bk >= 0 && progress >= a.nextFrom && attacks.next[current_][bk] >= 0) {
            startAttack(attacks.next[current_][bk]);
        } else if (progress >= 1.0f) {
            last_ = current_;
            current_ = -1;
            sinceAttack_ = 0;
            // A remembered press that this attack has no follow-up for starts afresh.
            if (bk >= 0) {
                sinceAttack_ = 99;
                comboText_.clear();
                startAttack(attacks.start[bk]);
            }
        }
    } else {
        sinceAttack_ += dt;
        if (kind >= 0) {
            int next = -1;
            if (last_ >= 0 && sinceAttack_ <= attacks.comboWindow) next = attacks.next[last_][kind];
            if (next < 0) {
                sinceAttack_ = 99;
                comboText_.clear();
                next = attacks.start[kind];
            }
            startAttack(next);
        }
    }
    if (current_ < 0) return;

    // The blade can only hit during its part of the attack.
    const AttackDef& a = attacks.attacks[current_];
    float progress = attackClock_ / a.time;
    if (progress < a.hitFrom || progress > a.hitTo) return;
    Vec3 facing(std::sin(player.facing), 0, std::cos(player.facing));
    float minDot = std::cos(radians(std::fmin(180.0f, a.arc)));
    for (size_t i = 0; i < demons.size(); ++i) {
        Demon& d = demons[i];
        if (!d.alive || hitThisSwing_[i]) continue;
        Vec3 to = d.pos - player.pos;
        float dist = length(to);
        if (dist > a.reach) continue;
        Vec3 flat(to.x, 0, to.z);
        float flatLen = length(flat);
        // Must be inside the blade's arc, unless it is right on top of him.
        if (dist > 1.2f && flatLen > 0.01f && dot(flat, facing) / flatLen < minDot) continue;

        hitThisSwing_[i] = true;
        hitDemon(d, a, facing);
    }
}

void ReaperScene::hitDemon(Demon& d, const AttackDef& a, const Vec3& facing) {
    d.hp -= a.damage;
    d.flash = 0.12f;
    if (demonTypes[d.type].swoop || demonTypes[d.type].ranged) {   // a hit breaks off its attack
        d.mode = Demon::Mode::Recover;
        d.modeTimer = demonTypes[d.type].recover;
        d.cooldown = std::fmax(d.cooldown, 0.4f);
    }
    demonPlay(d, "hurt", true);
    d.barTimer = 3.0f;
    bool heavy = a.damage >= 2;
    hitStop_ = std::fmax(hitStop_, tuning.hitStopDeal * (heavy ? 1.8f : 1.0f));
    if (heavy) shake_ = std::fmax(shake_, 0.15f);

    // Sparks where the blade bites, and the damage dealt floating up.
    Burst sparks;
    sparks.at = d.pos;
    sparks.count = heavy ? 22 : 12;
    sparks.direction = facing;
    sparks.spread = 0.8f;
    sparks.speedMin = 3;
    sparks.speedMax = heavy ? 9.0f : 6.0f;
    sparks.sizeMin = 0.04f;
    sparks.sizeMax = 0.09f;
    sparks.lifeMin = 0.15f;
    sparks.lifeMax = 0.35f;
    sparks.color = {255, 250, 235, 255};
    sparks.color2 = demonTypes[d.type].body;
    sparks.gravity = 6;
    sparks.drag = 4;
    sparks.shape = Shape::Box;
    particles.burst(sparks);
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d", a.damage);
    damageNumbers.push_back({d.pos + Vec3(0, 0.8f * demonTypes[d.type].size, 0), buf,
                             heavy ? Color{255, 210, 80, 255} : Color{255, 255, 255, 255}, 0, heavy ? 36 : 28});

    if (d.hp <= 0) {
        d.alive = false;
        Burst puff = sparks;
        puff.count = 26;
        puff.spread = 1.0f;
        puff.color = demonTypes[d.type].body;
        puff.color2 = demonTypes[d.type].wings;
        puff.sizeMin = 0.08f;
        puff.sizeMax = 0.2f * demonTypes[d.type].size;
        puff.shape = Shape::Sphere;
        puff.gravity = 2;
        particles.burst(puff);
        for (int s = 0; s < d.souls; ++s) {
            Soul soul;
            float ang = static_cast<float>(s) * 2.4f;
            soul.pos = soul.prev = d.pos + Vec3(std::cos(ang) * 0.5f, 0.3f, std::sin(ang) * 0.5f);
            souls.push_back(soul);
        }
    } else {
        Vec3 flat(d.pos.x - player.pos.x, 0, d.pos.z - player.pos.z);
        float fl = length(flat);
        Vec3 away = fl > 0.01f ? flat * (1.0f / fl) : facing;
        // Bigger demons are pushed less.
        float give = 1.0f / demonTypes[d.type].size;
        d.push = (away * (4.0f + 3.0f * static_cast<float>(a.damage)) + Vec3(0, a.launch, 0)) * give;
        d.stun = a.launch > 0 ? 0.9f : 0.4f;
        // A hit breaks off an attack it was winding up (or a spit on its way).
        if (d.mode == Demon::Mode::Windup) {
            d.mode = Demon::Mode::Chase;
            d.modeTimer = 0;
        }
        d.spitIn = -1;
    }
}

void ReaperScene::updateSouls(float dt) {
    // Freed souls hang for a moment, then fly to Grim.
    for (Soul& s : souls) {
        s.age += dt;
        if (s.age < 0.35f) { s.pos.y += 1.2f * dt; continue; }
        s.speed = std::fmin(tuning.soulSpeed, s.speed + 30.0f * dt);
        Vec3 to = player.pos - s.pos;
        float len = length(to);
        if (len > 0.001f) s.pos += to * (std::fmin(s.speed * dt, len) / len);
    }
    size_t before = souls.size();
    souls.erase(std::remove_if(souls.begin(), souls.end(), [&](const Soul& s) {
        return s.age >= 0.35f && length(player.pos - s.pos) < tuning.collectRadius;
    }), souls.end());
    soulsCollected += static_cast<int>(before - souls.size());
}
