// "Grim": Death's son kills demons with his scythe to free the souls they
// hold, and collects those souls as currency.
// This scene is the whole game. It only uses the engine core, so it can be
// launched from another game later as a minigame.
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>
#include "../../engine/core/character.h"
#include "../../engine/core/collision.h"
#include "../../engine/core/datafile.h"
#include "../../engine/core/engine.h"
#include "../../engine/core/orbit_camera.h"
#include "../../engine/core/partanim.h"
#include "../../engine/core/particles.h"
#include "../../engine/core/rig_model.h"

struct GameTuning {
    float demonAggroRange = 9.0f;   // demons chase Grim inside this distance
    float huntRushRange = 14.0f;    // horde enemies further than this from Grim...
    float huntRush = 1.5f;          // ...move this much faster again on top of their speed
    float demonTouchRadius = 1.1f;  // touching a demon knocks Grim back
    float knockback = 9.0f;         // sideways speed of that knock
    float knockbackUp = 7.0f;       // upward speed of that knock
    float soulSpeed = 14.0f;        // freed souls fly to Grim at up to this speed
    float collectRadius = 1.0f;
    float killPlaneY = -25.0f;      // falling below this returns Grim to the start

    float grimHealth = 100;         // Grim's health
    float hurtInvulnerable = 0.9f;  // seconds Grim cannot be hurt again after a hit
    float hurtStun = 0.3f;          // seconds he flinches and cannot act
    float respawnDelay = 2.0f;      // seconds after dying before he is back at the start
    float demonAttackCooldown = 1.2f; // seconds a demon waits between touches that hurt
    int maxAttackers = 2;           // swooping enemies that may wind up or lunge at once (the rest circle)
    int maxRangedAttackers = 2;     // ranged enemies that may be aiming at once
    float demonSpacing = 1.3f;      // swooping enemies keep about this far apart (metres, at size 1)
    float rollSpeed = 12.5f;        // dodge roll speed, metres per second
    float rollTime = 0.38f;         // seconds a roll lasts: it ends as his feet land
    float rollSafeFrom = 0.05f;     // part of the roll (0..1) when Grim cannot be hurt...
    float rollSafeTo = 0.85f;       // ...until here
    float rollCooldown = 0.2f;      // seconds after a roll before the next
    float hitStop = 0.07f;          // seconds the action freezes when Grim is hit
    float hitStopDeal = 0.04f;      // ...and when he lands a hit (heavier hits freeze longer)

    // Hara, Grim's sidekick.
    eng::Vec3 haraPerch{0.28f, 0.44f, -0.20f}; // where she sits, from Grim's torso joint (+x is his left)
    float haraSize = 1.7f;          // drawn at this scale
    float haraUpright = 0.5f;       // 0 = she turns fully with Grim's torso, 1 = stays upright
    float haraHopHeight = 0.9f;     // how high she hops while Grim rolls
    float fireballSpeed = 18;       // metres per second
    float fireballDamage = 1;
    float fireballCooldown = 0.4f;  // seconds between fireballs (holding RT keeps firing)
    float fireballDelay = 0.10f;    // seconds from the press to the fireball leaving her mouth
    float fireballLife = 1.2f;      // seconds before it fizzles out
    float fireballRadius = 0.25f;   // size for hitting demons
    float fireballRange = 16;       // demons nearer than this, roughly ahead, are aimed at
    float fireballAimCone = 75;     // degrees either side of where Grim faces that count as ahead
    float fireballHoming = 5;       // how hard it turns towards its demon (radians per second)
    void load(const eng::DataFile& file);
};

// A kind of demon, from demons.txt. Stronger kinds are differently coloured.
struct DemonType {
    std::string name;
    int health = 1;
    float damage = 8;          // health taken from Grim by a touch
    float speed = 2.5f;        // metres per second
    float size = 1.0f;         // drawn and touched at this scale
    eng::Color body{170, 44, 40, 255}, wings{110, 26, 30, 255}, eyes{250, 230, 90, 255};
    // Optional settings, written name=value after the colours in demons.txt:
    std::string model;         // model=FILE: its own rig file (else the stand-in demon, recoloured)
    bool swoop = false;        // attack=swoop: hovers, winds up, lunges to bite (else hurts on touch)
    float windup = 0.45f;      // windup=: seconds of warning before the lunge
    float lungeSpeed = 9.0f;   // lunge_speed=: metres per second
    float lungeTime = 0.35f;   // lunge_time=: seconds the lunge lasts
    float range = 3.0f;        // range=: how far off it hovers before lunging
    float hover = 0.7f;        // hover=: how high above Grim's middle it hovers
    float recover = 0.8f;      // recover=: seconds it backs off after a lunge
    float biteRadius = 0.45f;  // bite=: how close its mouth must come to Grim to hurt him
    // ground=1: it runs on the ground instead of flying: walls stop it, it
    // pounces rather than dives, and it gallops (run) or stands (idle). Its
    // model's origin is at its feet; middle= is the height of its middle (in
    // the model's units). Ground and flying enemies do not crowd each other,
    // so a hound runs freely under bats.
    bool ground = false;
    float middle = 0.8f;
    float hop = 0.45f;         // hop=: how high a ground kind leaves the floor as it lunges
    // The Soul Cats: sense= is how far off it notices Grim (other kinds:
    // demon_aggro_range in tuning.txt), and it also hears a fight near it;
    // behind=1: once it has found him it sneaks round, wide and out of his
    // sight, to get behind him, and only strikes from there; sneak= is how
    // much harder a hit on his back is.
    float sense = 0;
    bool behind = false;
    float sneak = 1;
    // breath=SECONDS: its shot is a breath of fire instead (the red Soul
    // Cat): it pours from its mouth for that long, reaching breath_range
    // metres in a cone breath_cone degrees either side, its projectile model
    // drawn stretched along it.
    float breath = 0;
    float breathRange = 5;
    float breathCone = 22;
    // The Soul Bears: up close (nearer than slash_range) it slashes with a
    // forepaw instead, left and right in turn (slash_windup, then slash_time
    // of swipe, for slash_damage, from its claw_l / claw_r sockets); its
    // lunge is a charge. charge_shots= fireballs (the red one: 2) leave its
    // back sockets (back_l, back_r) charge_shot_at seconds into the charge,
    // aimed charge_shot_spread metres to either side of Grim, so stepping out
    // of the charge's way is no escape.
    float slashRange = 0;
    float slashDamage = 0;
    float slashWindup = 0.45f;
    float slashTime = 0.3f;
    int chargeShots = 0;
    float chargeShotAt = 0.33f;
    float chargeShotSpread = 1.3f;
    float chargeShotDamage = 0;   // charge_shot_damage=: each one's damage (0: as its bite)
    // Ranged kinds: melee_range= switches it to its melee attack (as attack=
    // swoop: windup=, lunge_*=, range=, bite=) while Grim is nearer than this,
    // back to shooting once he is well clear. spit_at= is how far into its
    // spit animation the shot leaves (0: at once); its fireball grows in its
    // mouth while it aims, so the one it holds is the one it spits.
    float meleeRange = 0;
    float spitAt = 0;
    // attack=ranged: shoots from the back (see updateRanged). Its damage
    // column is the damage of each shot.
    bool ranged = false;
    float keep = 8.0f;         // keep=: how far from Grim it hangs back
    float aim = 0.6f;          // aim=: seconds of warning before each shot
    float shotSpeed = 11.0f;   // shot_speed=: metres per second
    float shotLife = 2.5f;     // shot_life=: seconds before a shot burns out
    float shotRadius = 0.3f;   // shot_radius=: how big a shot is for hitting Grim
    float shotCooldown = 2.5f; // shot_cooldown=: seconds between its shots
    float shotSize = 2.5f;     // shot_size=: drawn at this scale
    std::string projectile;    // projectile=FILE: the shot's model (else a glowing ball)
    int projectileModel = -1;  // index into the loaded projectile models
};

// One attack, loaded from attacks.txt.
struct AttackDef {
    std::string name, anim;
    float time = 0.4f;        // seconds
    float hitFrom = 0.3f;     // part of the attack (0..1) when the blade can hit...
    float hitTo = 0.6f;       // ...until here
    float nextFrom = 0.6f;    // from here the next attack of a combo can begin
    int damage = 1;
    float reach = 2.5f;       // metres
    float arc = 75.0f;        // degrees either side of straight ahead (180 = all round)
    float lunge = 2.0f;       // forward step speed at the start, metres per second
    float launch = 0.0f;      // upward speed given to demons that are hit
};

enum class Press { None, Light, Heavy };

// All attacks and how they chain into combos.
struct AttackSet {
    std::vector<AttackDef> attacks;
    int start[2] = {-1, -1};                 // first attack for a light / heavy press
    std::vector<std::array<int, 2>> next;    // per attack: what a light / heavy press leads to
    float comboWindow = 0.3f;                // a press this soon after an attack still continues the combo
    int find(const std::string& name) const;
    // Returns false and fills error on a mistake.
    bool load(const eng::DataFile& file, std::string* error);
};

class ReaperScene : public eng::Scene {
public:
    struct Demon {
        eng::Vec3 home, pos;
        eng::Vec3 prevPos;    // pos and facing at the start of the last step (for smooth drawing)
        float prevFacing = 0;
        int type = 0;         // index into demonTypes
        int souls = 1;        // souls released when it dies
        int maxHp = 1, hp = 1;
        float cooldown = 0;   // seconds until its touch can hurt Grim again
        float flash = 0;      // seconds of white flash after being hit
        float barTimer = 0;   // seconds its health bar stays up
        bool alive = true;
        float facing = 0;
        float stun = 0;       // seconds it backs off after a hit or a touch
        eng::Vec3 push;       // velocity while stunned
        eng::Animator anim;
        // Swooping kinds (attack=swoop): what it is doing, and for how long.
        enum class Mode { Chase, Windup, Lunge, Recover } mode = Mode::Chase;
        float modeTimer = 0;
        eng::Vec3 lungeDir;
        float side = 1;       // which way it circles while hovering
        float animSpeed = 1;  // how fast its animation plays (a ground kind's gallop follows its speed)
        int engaged = -1;     // when it joined the fight against Grim (order), or -1
        bool horde = false;   // spawned by horde mode (removed when the horde ends)
        bool hunt = false;    // goes for Grim wherever he is, not only when he is near
        float damageScale = 1;   // later horde rounds hit harder
        float breathing = 0;     // time left of its breath of fire
        int slash = 0;           // the attack under way is a paw slash: 1 left, 2 right
        bool melee = false;      // a ranged kind fighting up close (melee_range)
        float shotWait = 0;      // a ranged kind: time until it may shoot again (shot_cooldown)
        float spitIn = -1;       // spitting: time until the shot leaves its mouth (-1: not spitting)
        bool chargeFired = false;   // its charge's fireballs are away
    };
    struct Soul {
        eng::Vec3 pos, prev;
        float speed = 0;
        float age = 0;
    };

    // --- Horde mode (horde.cpp). In a level with an altar (the training
    // area), using the altar starts round 1 of up to `rounds`: each round's
    // enemies come in from the horde spawn points round the arena and hunt
    // Grim. After every `checkpoint`th round he chooses to keep going or end
    // it; after the last round it is won. Falling ends it. The level's own
    // enemies step aside while it runs and come back after. Rules in horde.txt.
    struct HordeKind {
        int type = 0;          // demon kind
        int from = 1;          // first round it comes in
        float count = 1;       // how many in that round
        float perRound = 0;    // how many more each round after (each boss round, for a boss)
        int souls = 1;         // souls each one holds
        bool boss = false;     // only on checkpoint rounds (10, 20, ...)
    };
    struct HordeRules {
        int rounds = 100;
        int checkpoint = 10;          // a choice after every this many rounds
        float breakTime = 4;          // seconds between rounds
        float firstBreak = 3;         // seconds before round 1
        float spawnGap = 0.35f;       // seconds between enemies coming in
        int maxAlive = 14;            // most of the horde on the floor at once; the rest wait
        float healthUp = 0.03f;       // extra health per round after the first (0.03 = +3%)
        float damageUp = 0.01f;       // extra damage per round after the first
        float bossHealth = 3;         // a boss has this many times its kind's health (on top of the rounds')
        float spawnDistance = 12;     // spawn points nearer Grim than this are not used
        std::vector<HordeKind> kinds;
    };
    enum class HordeState { Off, Break, Fighting, Choice };
    HordeRules hordeRules;
    HordeState hordeState() const { return hordeState_; }
    bool hordeRunning() const { return hordeState_ != HordeState::Off; }
    int hordeRound() const { return hordeRound_; }
    int hordeBest() const { return hordeBest_; }
    int hordeLeft() const;                       // enemies still to beat this round
    struct HordeEntry {
        int type = -1;
        int souls = 1;
        bool boss = false;
    };
    std::vector<HordeEntry> hordeRoundEntries(int round) const;   // who comes in a round, bosses included
    std::vector<int> hordeRoundTypes(int round) const;     // just their kinds
    bool hasAltar() const { return altarSet_; }
    const eng::RigModel& typeModel(int type) const { return *typeModels_[static_cast<size_t>(type)]; }   // each kind's model
    bool nearAltar() const;
    const std::string& hordeMessage() const { return hordeMessage_; }
    void startHorde();
    void endHorde(const std::string& message);

    // levelFile: which level to load (in the assets folder); empty means the
    // one tuning.txt names ("level"), or level1.txt.
    explicit ReaperScene(std::string assetsDir, std::string levelFile = "");
    const std::string& levelFile() const { return levelFile_; }
    // Going to another level (a portal or a stage exit): fades out, loads it,
    // puts Grim at its arrival point for where he came from (or its spawn),
    // fades back in. Souls and his health go with him.
    void goToLevel(const std::string& file);
    bool travelling() const { return !travelTo_.empty() || fade_ > 0; }
    // True when the drawn pose starts where he is now. A level swap leaves
    // this true, so the frame of the swap cannot show the place he just left.
    bool swapSettled() const;

    void frameUpdate(eng::Engine&, float frameDt, const eng::Input&) override;
    void fixedUpdate(eng::Engine&, float dt, const eng::Input&) override;
    void draw(eng::Engine&, eng::Renderer&, float alpha) override;

    // Reloads every data file and restarts the level. Returns false if a file
    // had a mistake; the message is then shown on screen.
    bool reload();

    eng::Character player;
    eng::OrbitCamera camera;
    eng::CollisionWorld world;
    eng::CharacterTuning charTuning;
    GameTuning tuning;
    AttackSet attacks;
    std::vector<Demon> demons;
    std::vector<DemonType> demonTypes;
    std::vector<Soul> souls;   // freed souls on their way to Grim
    int soulsCollected = 0;    // the currency

    // Grim's health.
    float health = 100, maxHealth = 100;
    bool godMode = false;               // test builds: Grim takes no damage (F2)
    bool dead() const { return deadTimer_ > 0; }
    bool invulnerable() const;          // just hurt, mid-roll, or dead
    bool rolling() const { return rollClock_ >= 0; }
    const std::string& animation() const { return heroAnim_.current(); }   // what Grim is playing
    float screenFlash() const { return flash_; }
    // Takes health from Grim (with the splash, flash and knock back) unless he
    // cannot be hurt right now. Returns true if it hurt him.
    bool hurtGrim(float amount, const eng::Vec3& from);

    // Hara rides on Grim's shoulder and spits fireballs (RT). She is her own
    // model: set haraWithGrim to false for parts of the game without her.
    bool haraWithGrim = true;
    // How much detail far models may drop, in pixels (1 = detail smaller than
    // a pixel; 0 = always draw every triangle).
    float lodPixels = 1.0f;
    struct Fireball {
        eng::Vec3 pos, vel, prev;
        float life = 0;
        int target = -1;   // demon it steers towards, or -1
    };
    std::vector<Fireball> fireballs;
    // Shots from ranged enemies, on their way.
    struct EnemyShot {
        eng::Vec3 pos, vel, prev;
        float life = 0;
        float damage = 10;
        float radius = 0.3f;
        int type = 0;      // the kind that fired it
    };
    std::vector<EnemyShot> enemyShots;
    const std::string& haraAnimation() const { return haraAnim_.current(); }
    bool haraHopping() const { return haraHop_ >= 0; }
    // Where Hara is and where her fireballs come from, as of the last step.
    eng::Vec3 haraPosition() const { return {haraRoot_.m[12], haraRoot_.m[13], haraRoot_.m[14]}; }
    eng::Vec3 haraMuzzle() const { return haraMuzzle_; }
    // Grim's torso joint in the world, as of the last step.
    eng::Vec3 grimTorso() const { return grimTorso_; }
    // The smallest gap between the scythe and Hara's body or head in the last
    // step, in metres (negative = touching).
    float haraScytheGap() const { return haraGap_; }

    // Short-lived numbers that float up from whoever was hit.
    struct DamageNumber { eng::Vec3 pos; std::string text; eng::Color color; float age = 0; int size = 26; };
    std::vector<DamageNumber> damageNumbers;
    eng::Particles particles;

    int demonsAlive() const;
    bool attacking() const { return current_ >= 0; }
    int demonTypeIndex(const std::string& name) const;
    // After changing demons' types by hand: points each at its kind's model.
    void reloadKeepingDemons();
    // Where a demon's bite point is (its "bite" socket, else its middle).
    eng::Vec3 demonBitePoint(const Demon& d) const;
    // Where a named socket (muzzle, bite...) of a demon's model is now.
    eng::Vec3 demonSocket(const Demon& d, const char* name) const;
    bool senses(const Demon& d, const DemonType& type, float dist) const;   // keen senses (sense=)
    float behindAngle(const Demon& d) const;   // where a behind=1 kind wants to be round Grim
    // Where a demon's model is drawn from, for it at pos facing facing (a
    // ground kind's model stands on its feet below its middle).
    eng::Mat4 demonRoot(const Demon& d, const eng::Vec3& pos, float facing) const;
    // How far through the current attack (0..1), or -1.
    float attackProgress() const { return current_ >= 0 ? attackClock_ / attacks.attacks[current_].time : -1.0f; }
    // The attack under way, or nullptr.
    const AttackDef* currentAttack() const { return current_ >= 0 ? &attacks.attacks[current_] : nullptr; }
    // Names of the attacks in the combo so far, e.g. "Light > Light > Heavy".
    const std::string& comboText() const { return comboText_; }
    bool finished() const { return !hordeRunning() && !demons.empty() && demonsAlive() == 0 && souls.empty(); }
    const std::string& error() const { return error_; }

private:
    void restart();
    // Remembers where everything is at the start of a step, so drawing can
    // show it partway between this step and the next (smooth at any frame rate).
    void snapshot();
    void updateAttack(float dt, Press press);
    void startAttack(int index);
    void startRoll();
    void hitDemon(Demon& d, const AttackDef& a, const eng::Vec3& facing);
    void updateHara(float dt, bool fire, bool fireHeld);
    void fireFireball();
    void updateFireballs(float dt);
    void updateRanged(Demon& d, const DemonType& type, float dt);
    void updateEnemyShots(float dt);
    std::vector<eng::RigModel*> projectileModels_;   // per projectile file (owned by models_)
    std::vector<eng::Animator> projectileAnims_;     // each one's spin
    // Places Hara for a Grim standing at feet (the matrices of his pose must be
    // in heroMats_), and poses her: fills haraMats_.
    eng::Mat4 haraTransform(const eng::Mat4& grimRoot) const;
    void drawHud(eng::Renderer& r);
    void respawn();
    void updateDemons(float dt);
    void updateSwoop(Demon& d, const DemonType& type, float dt);
    int engageCounter_ = 0;
public:
    // A swooping demon's place in the fight: 0 for the first to go for Grim
    // (it attacks from where it came), 1, 2... for those that joined after
    // (they flank him), -1 if it is not fighting.
    int attackRank(const Demon& d) const;
private:
    void demonPlay(Demon& d, const char* anim, bool restart = false);
    // A ground kind on the move: gallops, stands and growls when it barely
    // moves, or slinks (its sneak clip, if it has one) while stalking.
    void demonGait(Demon& d, const DemonType& type, float moved, float dt, bool stalking);
    void updateSouls(float dt);
    std::string path(const std::string& file) const { return assetsDir_ + "/" + file; }

    std::string assetsDir_;
    std::string error_;
    std::vector<eng::FileWatcher> watchers_;
    void watchFiles();
    float watchTimer_ = 0;

    struct LevelBox { eng::AABB box; eng::Color color; };
    std::vector<LevelBox> levelBoxes_;
    std::string levelOverride_, levelFile_ = "level1.txt";
    float spawnFacing_ = -1000.0f;   // radians, from the spawn line; -1000 = not given
    eng::RigModel* mapModel_ = nullptr;     // the level's map model (map line), if any
    eng::Animator mapAnim_;
    std::string collisionFile_;        // the level's collision file (collision line), if any
    std::string groundFile_;           // the level's height-map ground (ground line), if any
    // Portals: walk into one and it takes you to its level.
    struct Portal {
        eng::Vec3 at;
        float radius = 1.5f;
        std::string level;
    };
    struct Arrival {
        std::string from;              // the level he came from
        eng::Vec3 at;
        float facing = 0;              // radians
    };
    std::vector<Portal> portals_;
    std::vector<Portal> exits_;        // stage exits: same shape, the line names the next level
    std::vector<Arrival> arrivals_;
    std::string travelTo_;             // the level being faded out to
    float fade_ = 0;                   // 0 clear .. 1 black
    // False until he has stood outside every exit and portal. Appearing
    // inside one (a spawn, or a target that refused him) does not send him on.
    bool travelArmed_ = false;
    // Empty if that level file can be loaded. A problem names the reason.
    std::string levelProblem(const std::string& file) const;
    void finishTravel();
    void settleTravel();

    // Horde mode.
    void updateHorde(float dt);
    void hordeChoice(bool keepGoing);
    void spawnHordeDemon(const HordeEntry& who);
    void clearHorde();
    void restoreLevelDemons();
    eng::Vec3 altar_;
    bool altarSet_ = false;
    std::vector<eng::Vec3> hordeSpawns_;
    HordeState hordeState_ = HordeState::Off;
    int hordeRound_ = 0, hordeBest_ = 0, levelDemons_ = 0, hordeSoulsAtStart_ = 0;
    float hordeTimer_ = 0, hordeSpawnTimer_ = 0, hordeMessageTimer_ = 0;
    std::vector<HordeEntry> hordeQueue_;           // still to come in this round
    std::string hordeMessage_;
    unsigned hordeRandom_ = 1;
    eng::Vec3 spawn_{0, 2, 0};
    eng::Color sky_{70, 60, 110, 255};

    eng::RigModel hero_, demonModel_, hara_;
    // Models loaded from files for enemy kinds and their shots, one per file.
    // They live across reloads: a model only re-reads (and re-uploads) a mesh
    // file that changed, so saving a data file does not pile up copies.
    std::map<std::string, eng::RigModel> models_;
    eng::RigModel* model(const std::string& file);   // loads (or refreshes) one; nullptr on error
    std::vector<eng::RigModel> standIns_;           // the stand-in demon, recoloured per kind
    std::vector<eng::RigModel*> typeModels_;        // each kind's model: in models_ or standIns_
    eng::Animator heroAnim_, haraAnim_;
    std::vector<eng::Mat4> heroMats_, haraMats_, haraLocal_;
    int torsoPart_ = -1, muzzlePart_ = -1;
    eng::Mat4 haraRoot_ = eng::Mat4::identity();
    eng::Vec3 haraMuzzle_, grimTorso_;
    float haraYaw_ = 0;          // radians she has turned to aim, relative to Grim
    float haraAimTimer_ = 0;     // seconds she keeps looking at her target
    eng::Vec3 haraAimAt_;
    float haraHop_ = -1;         // seconds into her hop off his shoulder, or -1
    float fireCooldown_ = 0;
    float shotDelay_ = -1;       // seconds until the fireball leaves her mouth, or -1
    int shotTarget_ = -1;
    bool pendingFire_ = false;   // a fireball pressed during a freeze
    float haraBusy_ = 0;         // seconds left of a one-off animation (shoot, flinch)
    eng::Vec3 haraAimDir_;       // where a fireball with no demon to aim at goes
    eng::Vec3 restTorso_{0, 1, 0};   // Grim's torso joint above his feet, standing
    void haraPlayOnce(const char* anim);
    // Points on the scythe (part, point in that part's frame) she keeps clear of.
    std::vector<std::pair<int, eng::Vec3>> scythePoints_;
    float haraGap_ = 1;
    // The smallest gap between the scythe and Hara placed at root.
    float scytheGap(const eng::Mat4& haraRoot) const;
    int pickFireTarget();
    eng::Vec3 prevPos_;
    float prevFacing_ = 0;     // Grim's facing at the start of the last step
    eng::Vec3 moveWish_;       // where the stick points, in the world
    int current_ = -1;         // attack under way
    int last_ = -1;            // the attack before it, for chaining
    float attackClock_ = 0;    // seconds into the current attack
    float sinceAttack_ = 99;   // seconds since the last attack ended
    Press buffered_ = Press::None;
    bool attackStarted_ = false;
    std::string comboText_;
    float comboTextTimer_ = 0;

    float rollClock_ = -1;     // seconds into a roll, or -1
    float rollCooldown_ = 0;
    eng::Vec3 rollDir_;
    Press rollBuffered_ = Press::None;
    float invulnerable_ = 0;   // seconds left of not being hurtable after a hit
    float hurtTimer_ = 0;      // seconds left of flinching
    float deadTimer_ = 0;      // seconds until respawn, while dead
    float landTimer_ = 0;      // seconds left of the landing squash
    bool jumpStarted_ = false;
    float hitStop_ = 0;        // seconds the action is frozen for impact
    Press pendingPress_ = Press::None;   // presses made during a freeze
    bool pendingDodge_ = false;
    float shake_ = 0;          // camera shake strength, fading
    float flash_ = 0;          // red screen flash, fading
    float shownHealth_ = 100;  // the health bar's trailing marker
    std::vector<bool> hitThisSwing_;
    float flip_ = 1.0f;        // 0..1 progress of the double-jump flip
    float cameraY_ = 0;
    float camReach_ = 1;   // how much of its distance the camera has before a wall
    bool cameraYSet_ = false;
    float frameDt_ = 0;
    double clock_ = 0;
    bool debug_ = false;
    bool gamepadHints_ = false;
};
