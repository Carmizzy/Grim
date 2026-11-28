// Horde mode: rounds of enemies in the training area, started at the altar.
//
// Off -> (altar used) -> Break (a short count-in) -> Fighting (the round's
// enemies come in from the spawn points, a few at a time) -> round cleared:
//   the last round           -> won, Off
//   every checkpoint round   -> Choice (the game waits: keep going or end)
//   otherwise                -> Break, next round
// Grim falling ends it. The level's own enemies step aside while it runs.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "reaper_scene.h"

using namespace eng;

namespace {
// Small, repeatable random numbers (the same run plays out the same way).
float nextRandom(unsigned& s) {
    s = s * 1664525u + 1013904223u;
    return static_cast<float>((s >> 8) & 0xFFFFFF) / 16777216.0f;
}
} // namespace

bool ReaperScene::nearAltar() const {
    if (!altarSet_) return false;
    Vec3 off = player.pos - altar_;
    return std::sqrt(off.x * off.x + off.z * off.z) < 2.6f && std::fabs(off.y) < 2.5f;
}

std::vector<ReaperScene::HordeEntry> ReaperScene::hordeRoundEntries(int round) const {
    std::vector<HordeEntry> out;
    bool bossRound = hordeRules.checkpoint > 0 && round % hordeRules.checkpoint == 0;
    for (const HordeKind& k : hordeRules.kinds) {
        if (round < k.from || (k.boss && !bossRound)) continue;
        float steps = static_cast<float>(round - k.from);
        if (k.boss) steps = std::floor(steps / static_cast<float>(std::max(1, hordeRules.checkpoint)));
        int n = static_cast<int>(std::floor(k.count + k.perRound * steps + 1e-4f));
        for (int i = 0; i < n; ++i) out.push_back({k.type, k.souls, k.boss});
    }
    return out;
}

std::vector<int> ReaperScene::hordeRoundTypes(int round) const {
    std::vector<int> out;
    for (const HordeEntry& e : hordeRoundEntries(round)) out.push_back(e.type);
    return out;
}

int ReaperScene::hordeLeft() const {
    int n = static_cast<int>(hordeQueue_.size());
    for (const Demon& d : demons) if (d.horde && d.alive) ++n;
    return n;
}

void ReaperScene::startHorde() {
    if (!altarSet_ || hordeRunning() || hordeSpawns_.empty() || hordeRules.kinds.empty()) return;
    levelDemons_ = std::min(levelDemons_, static_cast<int>(demons.size()));
    for (Demon& d : demons) d.alive = false;   // the training enemies step aside
    enemyShots.clear();
    fireballs.clear();
    shotTarget_ = -1;
    hordeRound_ = 1;
    hordeState_ = HordeState::Break;
    hordeTimer_ = hordeRules.firstBreak;
    hordeQueue_.clear();
    hordeSoulsAtStart_ = soulsCollected;
    hordeRandom_ = 12345u;
    hordeMessage_.clear();
    hordeMessageTimer_ = 0;
}

void ReaperScene::clearHorde() {
    // Take the horde's enemies out (they are all after the level's own).
    if (static_cast<int>(demons.size()) > levelDemons_) demons.resize(static_cast<size_t>(levelDemons_));
    hitThisSwing_.assign(demons.size(), false);
    fireballs.clear();   // they may be steering at an enemy that is gone
    shotTarget_ = -1;
    enemyShots.clear();
    hordeQueue_.clear();
    hordeState_ = HordeState::Off;
}

void ReaperScene::restoreLevelDemons() {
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
}

void ReaperScene::endHorde(const std::string& message) {
    if (!hordeRunning()) return;
    clearHorde();
    restoreLevelDemons();
    hordeMessage_ = message;
    hordeMessageTimer_ = 6.0f;
}

void ReaperScene::hordeChoice(bool keepGoing) {
    if (hordeState_ != HordeState::Choice) return;
    if (keepGoing) {
        ++hordeRound_;
        hordeState_ = HordeState::Break;
        hordeTimer_ = hordeRules.breakTime;
    } else {
        char buf[160];
        std::snprintf(buf, sizeof buf, "Horde ended after round %d. %d souls this run.", hordeRound_,
                      soulsCollected - hordeSoulsAtStart_);
        endHorde(buf);
    }
}

void ReaperScene::spawnHordeDemon(const HordeEntry& who) {
    const int type = who.type, souls = who.souls;
    const DemonType& t = demonTypes[type];
    // A spawn point not too near Grim (any of them at random, a little apart
    // so a group does not appear in one spot); if he is near them all, the
    // farthest.
    std::vector<int> far;
    int farthest = 0;
    float best = -1;
    for (size_t i = 0; i < hordeSpawns_.size(); ++i) {
        Vec3 off = hordeSpawns_[i] - player.pos;
        float dist = std::sqrt(off.x * off.x + off.z * off.z);
        if (dist >= hordeRules.spawnDistance) far.push_back(static_cast<int>(i));
        if (dist > best) { best = dist; farthest = static_cast<int>(i); }
    }
    int pick = far.empty() ? farthest
                           : far[std::min(far.size() - 1, static_cast<size_t>(nextRandom(hordeRandom_) * static_cast<float>(far.size())))];
    Vec3 at = hordeSpawns_[static_cast<size_t>(pick)];
    float a = nextRandom(hordeRandom_) * 2.0f * PI, r = 1.5f * nextRandom(hordeRandom_);
    at += Vec3(std::cos(a) * r, 0, std::sin(a) * r);
    at.y += t.ground ? t.middle * t.size : (t.ranged ? 2.5f : (t.swoop ? 1.7f : 1.6f));

    Demon d;
    d.type = type;
    d.home = d.pos = d.prevPos = at;
    d.souls = souls;
    float grow = 1.0f + hordeRules.healthUp * static_cast<float>(hordeRound_ - 1);
    if (who.boss) grow *= std::fmax(1.0f, hordeRules.bossHealth);   // a boss: much tougher than its kind
    d.maxHp = d.hp = std::max(1, static_cast<int>(std::lround(static_cast<float>(t.health) * grow)));
    d.damageScale = 1.0f + hordeRules.damageUp * static_cast<float>(hordeRound_ - 1);
    d.horde = d.hunt = true;
    d.side = nextRandom(hordeRandom_) < 0.5f ? -1.0f : 1.0f;
    Vec3 to = player.pos - at;
    d.facing = d.prevFacing = std::atan2(to.x, to.z);
    d.anim.setRig(&typeModels_[type]->rig);
    demons.push_back(d);
    Demon& placed = demons.back();
    demonPlay(placed, t.ground ? "idle" : "fly", true);
    hitThisSwing_.push_back(false);

    // It comes in with a puff of its colours.
    Burst puff;
    puff.at = at;
    puff.count = 18;
    puff.spread = 1.0f;
    puff.speedMin = 1;
    puff.speedMax = 4;
    puff.sizeMin = 0.06f;
    puff.sizeMax = 0.16f * t.size;
    puff.lifeMin = 0.25f;
    puff.lifeMax = 0.6f;
    puff.color = t.body;
    puff.color2 = t.wings;
    puff.gravity = -1;
    puff.drag = 3;
    puff.shape = Shape::Sphere;
    particles.burst(puff);
}

void ReaperScene::updateHorde(float dt) {
    if (hordeMessageTimer_ > 0) hordeMessageTimer_ -= dt;
    if (hordeMessageTimer_ <= 0) hordeMessage_.clear();
    if (!hordeRunning() || hordeState_ == HordeState::Choice) return;
    if (dead()) {
        char buf[160];
        std::snprintf(buf, sizeof buf, "Grim fell on round %d. %d souls this run.", hordeRound_,
                      soulsCollected - hordeSoulsAtStart_);
        hordeBest_ = std::max(hordeBest_, hordeRound_ - 1);
        endHorde(buf);
        return;
    }
    if (hordeState_ == HordeState::Break) {
        hordeTimer_ -= dt;
        if (hordeTimer_ > 0) return;
        hordeState_ = HordeState::Fighting;
        hordeQueue_ = hordeRoundEntries(hordeRound_);
        // Mixed up, so every kind is in the fight from the start.
        for (size_t i = hordeQueue_.size(); i > 1; --i)
            std::swap(hordeQueue_[i - 1], hordeQueue_[static_cast<size_t>(nextRandom(hordeRandom_) * static_cast<float>(i))]);
        hordeSpawnTimer_ = 0;
        return;
    }
    // Fighting: bring them in a few at a time.
    int alive = 0;
    for (const Demon& d : demons) if (d.horde && d.alive) ++alive;
    hordeSpawnTimer_ -= dt;
    if (!hordeQueue_.empty() && alive < hordeRules.maxAlive && hordeSpawnTimer_ <= 0) {
        auto next = hordeQueue_.front();
        hordeQueue_.erase(hordeQueue_.begin());
        spawnHordeDemon(next);
        hordeSpawnTimer_ = hordeRules.spawnGap;
        ++alive;
    }
    if (!hordeQueue_.empty() || alive > 0) return;

    // Round cleared. Drop the beaten enemies, so the list does not grow.
    demons.erase(std::remove_if(demons.begin() + levelDemons_, demons.end(), [](const Demon& d) { return !d.alive; }),
                 demons.end());
    hitThisSwing_.assign(demons.size(), false);
    fireballs.clear();
    shotTarget_ = -1;
    hordeBest_ = std::max(hordeBest_, hordeRound_);
    char buf[160];
    if (hordeRound_ >= hordeRules.rounds) {
        std::snprintf(buf, sizeof buf, "The horde is beaten: all %d rounds! %d souls this run.", hordeRules.rounds,
                      soulsCollected - hordeSoulsAtStart_);
        endHorde(buf);
    } else if (hordeRules.checkpoint > 0 && hordeRound_ % hordeRules.checkpoint == 0) {
        hordeState_ = HordeState::Choice;
    } else {
        ++hordeRound_;
        hordeState_ = HordeState::Break;
        hordeTimer_ = hordeRules.breakTime;
    }
}
