# Notes for coding agents

**New to the project? Read `docs/TEAM.md` first**: who does what (the owner
decides and tests, the Grokbots build, Claude supervises and reviews), how
work flows through pull requests, the backlog and its open questions. These
notes are the technical detail, kept as a running log: older entries say
"owner:" for the owner's exact requests, which remain the spec.

This is the owner's own C++ game engine and its first game, **Grim**: a 3D
platformer (Ratchet & Clank / Jak and Daxter style) where Grim, son of Death,
kills demons with a scythe to free the souls inside them. Read `docs/DESIGN.md`
for the intent, story, decisions and next steps. `README.md` is the owner's
guide to building and playing.

The owner tests on a Windows PC (Visual Studio 2026, CMake, raylib 5.5) and
reports what he sees. Explain changes to him in plain language: what changed,
how to try it, what to look for.

## Build and test

Windows (the owner): open the folder in Visual Studio, Build > Build All, run
`grim.exe` (in `out/build/x64-debug/`). `core_tests.exe` runs the tests.

Anywhere, without a window (the core, the game logic and the tools):

    cmake -S . -B build -DBUILD_GAME=OFF
    cmake --build build -j8
    ./build/core_tests          # must print "... checks, 0 failed"

`-DBUILD_GAME=ON` (the default) also downloads raylib and builds `grim`.
Everything except `engine/platform/` and `games/platformer/main.cpp` builds and
is tested without raylib. Keep it that way.

## Smoothness (keep it this way)

- Everything that moves is drawn between fixed steps: `ReaperScene::snapshot()`
  runs at the start of every step (positions, facings, `Animator::snapshot()`
  for poses) and drawing lerps with the engine's `alpha`. Anything new that
  moves needs a `prev` too.
- Models have levels of detail (`tools/make_lods.py`, run by the converters;
  `.mesh` version 2). Drawing passes a `detail` allowance: one pixel's size at
  the model's distance (Grim and Hara: 0.4 of that). `lodPixels = 0` forces
  full detail.
- `Animator::matrices` reuses its scratch; don't allocate per frame in draw.
- Data reloads reuse models (`ReaperScene::models_`): never rebuild a
  `RigModel` per reload, or its meshes upload again.
- The window code snaps the frame time to the monitor's refresh interval when
  it is close; Release is the build to judge feel and frame rate by.

## Layout

- `engine/core/` engine, plain C++17, no third-party code. Fixed 120 Hz step
  with interpolated drawing (`engine.h`), a scene stack (pushing a scene pauses
  the one below: the hook for minigames), text data files with hot reload
  (`datafile.h`), collision against boxes and upright solids (`collision.h`), the run/jump character
  (`character.h`), parts/bone animation with quaternion blending
  (`partanim.h`), rigs with meshes (`rig_model.h`, `mesh.h`), particles
  (`particles.h`), and the `Renderer` interface every draw goes through.
- `engine/platform/` the only code that knows raylib: window, input
  (keyboard, mouse, any controller slot), drawing. Implements `Renderer`.
- `games/platformer/` the Grim game (`ReaperScene`): `reaper_scene.cpp`
  (loading, Grim, combat), `hara.cpp`, `enemies.cpp`, `scene_draw.cpp` (drawing
  and HUD). Uses only the core.
- `assets/platformer/` all game data, reloaded while the game runs.
- `tools/` the Blender converter, the animation generator and two preview
  tools (below).
- `tests/core_tests.cpp` the tests.

## Conventions

- Character space: +y up, +z the way Grim faces, +x his left. Metres, seconds.
  Data files use degrees; code uses radians.
- Data files are one record per line, `#` comments, mistakes reported in game
  as a red `DATA ERROR` line with file and line number. New tunable numbers go
  in the data files (`tuning.txt`, `attacks.txt`, `demons.txt`), not in code.
- Comments say why, in plain words. No new dependencies in `engine/core`.

## Generated files: do not edit by hand

| File | Made by |
|---|---|
| `assets/platformer/grim.txt` | `python tools/grim_anims.py` |
| `assets/platformer/grim/grim.mesh`, `grim/bones.txt` | `tools/blend_to_grim.py` from `Grim_Reaper.blend` |
| `assets/platformer/scythes/grim_scythe.mesh`, `grim_scythe_bones.txt` | `tools/blend_to_grim.py` from `Grim_Scythe.blend` |
| `assets/platformer/hara/hara.txt` | `python tools/hara_anims.py` |
| `assets/platformer/hara/hara.mesh`, `hara/bones.txt` | `tools/parts_to_grim.py` from `Hara.blend` + `tools/hara_parts.txt` |
| `assets/platformer/enemies/soul_bat/soul_bat.txt`, `soul_bat_red/soul_bat_red.txt`, `fireball/fireball.txt` | `python tools/soul_bat_anims.py` |
| `assets/platformer/enemies/soul_bat_red/*.mesh, bones.txt`, `fireball/*` | `tools/parts_to_grim.py` from `Soul_Bat_Red.blend` + `tools/soul_bat_red_parts.txt` / `tools/fireball_parts.txt` |
| `assets/platformer/enemies/soul_bat/soul_bat.mesh`, `bones.txt` | `tools/parts_to_grim.py` from `Soul_Bat.blend` + `tools/soul_bat_parts.txt` |
| `assets/platformer/enemies/soul_hound/soul_hound.txt`, `soul_hound_red/soul_hound_red.txt`, `hound_fireball/hound_fireball.txt` | `python tools/soul_hound_anims.py` |
| `assets/platformer/enemies/soul_hound_red/*.mesh, bones.txt`, `hound_fireball/*` | `tools/parts_to_grim.py` from `Soul_Hound_Red.blend` + `tools/soul_hound_red_parts.txt` / `tools/hound_fireball_parts.txt` |
| `assets/platformer/enemies/soul_goblin/soul_goblin.txt`, `soul_hobgoblin/soul_hobgoblin.txt`, `soul_goblin_red/soul_goblin_red.txt`, `soul_hobgoblin_red/soul_hobgoblin_red.txt`, `hob_fireball/hob_fireball.txt` | `python tools/soul_goblin_anims.py` |
| `assets/platformer/enemies/soul_cat/soul_cat.txt`, `soul_cat_red/soul_cat_red.txt`, `cat_breath/cat_breath.txt`, `soul_bear/soul_bear.txt`, `soul_bear_red/soul_bear_red.txt` | `python tools/soul_hound_anims.py` (cats and bears have the hound's bones, prefixes `cat_`, `bear_`) |
| `assets/platformer/enemies/soul_bear/*.mesh, bones.txt`, `soul_bear_red/*` | `tools/parts_to_grim.py` from `Soul_Bear.blend` / `Soul_Bear_Red.blend` + `tools/soul_bear_parts.txt`, `soul_bear_red_parts.txt` |
| `assets/platformer/enemies/soul_cat/*.mesh, bones.txt`, `soul_cat_red/*`, `cat_breath/*` | `tools/parts_to_grim.py` from `Soul_Cat.blend` / `Soul_Cat_Red.blend` + `tools/soul_cat_parts.txt`, `soul_cat_red_parts.txt`, `cat_breath_parts.txt` |
| `assets/platformer/enemies/soul_goblin_red/*.mesh, bones.txt` | `tools/parts_to_grim.py` from `Soul_Goblin_Red.blend` + `tools/soul_goblin_red_parts.txt` |
| `assets/platformer/enemies/soul_hobgoblin_red/*.mesh, bones.txt` | `tools/blend_to_grim.py` from `red-soul-hobgoblin.blend`, same options as the hobgoblin |
| `assets/platformer/enemies/hob_fireball/*.mesh, bones.txt` | `tools/parts_to_grim.py` from `red-soul-hobgoblin.blend` + `tools/hob_fireball_parts.txt` |
| `assets/platformer/enemies/soul_goblin/soul_goblin.mesh`, `bones.txt` | `tools/parts_to_grim.py` from `Soul_Goblin.blend` + `tools/soul_goblin_parts.txt` |
| `assets/platformer/enemies/soul_hobgoblin/soul_hobgoblin.mesh`, `bones.txt` | `tools/blend_to_grim.py` from `soul-hobgoblin.blend` `--prefix hob_ --merge tools/soul_hobgoblin_bones.txt --overlap 0.2` |
| `assets/platformer/maps/deaths_bungalow/deaths_bungalow.mesh`, `bones.txt` | `tools/parts_to_grim.py` from `deaths-bungalow.blend` + `tools/deaths_bungalow_parts.txt` (`lods off`) |
| `assets/platformer/maps/deaths_bungalow/ground.hf`, `markers.txt` | `tools/blend_heightfield.py` from `deaths-bungalow.blend` + `tools/deaths_bungalow_ground.txt` |
| `assets/platformer/maps/the_cell/the_cell.mesh`, `bones.txt` | `tools/parts_to_grim.py` from `the_cell.blend` + `tools/the_cell_parts.txt` (`lods off`) |
| `assets/platformer/maps/the_cell/collision.txt`, `markers.txt` | `tools/blend_collision.py` from `the_cell.blend` |
| `assets/platformer/enemies/soul_hound/soul_hound.mesh`, `bones.txt` | `tools/parts_to_grim.py` from `Soul_Hound.blend` + `tools/soul_hound_parts.txt` |

The converter commands are in `README.md`. They need Python 3 and numpy.
`parts_to_grim.py` is for models with no armature (each piece its own object):
a rules file maps pieces to bones by name pattern and gives each bone's pivot.

## Animation

All of Grim's animations are written in `tools/grim_anims.py`, which describes
poses as directions in character space and solves them into rotation keys in
the engine's exact rotation order. Key ideas:

- `aim`, `hand`, `local`, `hang`: bone directions, hand orientation, raw
  angles, dangling pieces.
- `reach_r` / `grab_l`: two-bone arm reaching so the fists hold the scythe;
  `regrip` and the per-attack `hands` track slide the fists along the shaft.
- `plant`: two-bone leg reaching keeps feet planted.
- `follow`: aims turn as little as possible from the previous key, so limbs
  never spin about their own length between keys.
- Attacks are a few designed moments (`ATTACKS`), blended and re-solved every
  15 ms. The blade faces the way it moves (`strike`, `after`/`settle` twirls,
  `twirl='under'`) so every attack cuts edge first.

Check animations visually without a window:

    ./build/rig_preview assets/platformer/grim.txt light_1 out.ppm 35 20 0 0.1 0.2
    ./build/scene_preview assets/platformer hurt frames_    # runs the real game scene

`PREVIEW_DIST`, `PREVIEW_FOCUS=hand.R` etc. adjust `rig_preview`'s camera.
The tests check every attack for: fists on the shaft, feet planted, blade
above the floor and edge first in its hit window, forearms not passing
through each other, fists off the chest; and Grim's model above the floor in
idle, run, land and roll. Keep those passing when changing animations.

## Hara (the sidekick)

Hara is a separate `RigModel` drawn on Grim's torso bone each frame
(`ReaperScene::haraTransform`), never merged into Grim's model: the game needs
Grim without her (`haraWithGrim = false`, F3 in test builds) and will want
Hara without Grim. Her settings are the `hara_*` and `fireball_*` lines in
`tuning.txt`. Details:

- She sits at `hara_perch` in the torso's frame, half following the torso's
  lean (`hara_upright`) so big swings rock her rather than throw her.
- Her resting pose (`perch` in `tools/hara_anims.py`) drapes her over his
  shoulder: body tipped nose-up (`DRAPE`) down his back, neck bent forward
  over the top. She does not dodge the scythe (the owner did not want it);
  `scytheGap` measures how close it comes, and a test keeps that from getting
  worse. The launcher and heavy 1 brush her head.
- During a roll she leaves the shoulder (`haraHop_`): an arc over where the
  seat would be on a standing Grim, blended in and out.
- RT starts her `shoot` animation; the fireball leaves her `hara_muzzle` bone
  `fireball_delay` later, aimed by `pickFireTarget`, and steers towards its
  demon (`fireball_homing`). Fireballs use `hitDemon` like the scythe.
- A standalone Hara (her own walking/flying controls) is not built yet; her
  rig and animations are self-contained for that.

## Levels and maps

- `tuning.txt` `level FILE` picks the level (default `level1.txt`).
  `ReaperScene(assets, levelFile)` overrides it; the tests pass `"level1.txt"`
  so their positions stay valid, and `testTheCell` checks the arena.
- Level keywords: `map FILE` (a rig model drawn at the origin, always at full
  detail: `Mat4::identity()`, detail 0), `collision FILE`, `spawn x y z
  [facing degrees]` (facing also puts the camera behind him), `sky`, `box`,
  `demon`, and the ones below (`ground`, `portal`, `exit`, `arrive`,
  `altar`, `horde_spawn`). They are one list, `levelKeyword()` in
  `reaper_scene.cpp`. `reload()` handles each name, and `levelProblem()`
  (the check before a portal or an exit travels) uses that same function.
  A new keyword is added there and handled in `reload()`. A keyword added
  only in the parser is refused on travel as an unknown keyword.
- Collision (`collision.h`): `boxes` (AABBs, the old levels) and `solids`
  (upright prisms: an outline of edges in x/z, holes allowed, ymin..ymax).
  Movers are round seen from above (radius = max(half.x, half.z)): `moveBox`
  pushes them out of solids sideways after the x/z step and lands/heads them
  on top/bottom in the y step; `groundBelow` and shadows see solid tops;
  `solidAt`/`clearTo` are point and line checks (the camera uses `clearTo`
  in `scene_draw.cpp`, coming in at once and easing out). `testSolids`
  covers the maths.
- `tools/blend_collision.py` splits the `COL_` meshes into connected pieces,
  checks each is an upright prism, and cancels side faces where blocks of
  one piece touch (opposite-facing, area-weighted), so only outlines remain.
- Death's Bungalow is the main hub and where the game starts (tuning.txt
  `level deaths_bungalow.txt`). Owner: its portal leads to The Cell (the
  only destination for now). My call: The Cell's entry gate leads back.
  Level lines `portal x y z radius LEVEL` (walk-in trigger, horizontal
  radius, not during a horde) and `arrive FROM x y z [facing]`;
  `goToLevel` fades out (0.35 s), `finishTravel` reloads with
  `levelOverride_`, keeps souls and health, and places Grim by `arrivals_`.
  `testBungalow`.
- A stage exit is the same kind of walk-in trigger for leaving a stage
  (DESIGN.md next step 4: "a stage exit that loads the next level file").
  Level line `exit x y z radius LEVEL`: LEVEL is the next level file, so
  which stage follows which stays data. It works during a horde (the fight
  belongs to the stage); a portal still does not. Bobby's call: collected
  souls and his health go with him, and so does the session's best horde
  round; the stage's enemies, loose souls, shots, the attack he was in and
  the horde itself do not. He appears at the next level's `arrive` line for
  the level he left, or at its spawn. A missing file, an unknown keyword, a
  missing map/ground/collision file or an unknown demon type does not
  switch: he stays, the error shows, and he has to step out of the trigger
  before it will try again. Appearing inside an exit (the spawn, or that
  refused trigger) does not send him on until he has stood outside one.
  The swap takes a fresh snapshot, so the fade-in cannot draw one frame of
  the place he left (`swapSettled`). Opt-in rooms `stage_exit_a.txt` and
  `stage_exit_b.txt` are not loaded by the game. `testStageExit`.
- Height-map ground (`Heightfield` in collision.h, level line `ground`): for
  maps without a collision mesh. `tools/blend_heightfield.py` rasterises the
  walkable objects' upward faces (4 samples per 0.25 m square, small holes
  filled) and marks squares blocked where other geometry sits 0.45..1.7 m
  above the floor, or where there is no floor. `moveBox` reverts an x or z
  step whose round footprint touches a blocked square or a rise over `step`,
  stands movers on the highest floor under them, and keeps them to it going
  down slopes (within 0.2 m); `groundBelow`, `solidAt` and `clearTo` know it.
  The bungalow's text signs (CU objects) are not converted (blank boards).
- Horde mode (`horde.cpp`, owner's design: started at an altar in the middle;
  the player may end after every 10 rounds or play to round 100). States
  Off -> Break -> Fighting -> (Choice every `checkpoint` rounds) -> ... ;
  `fixedUpdate` returns early during Choice (A keeps going, B ends).
  Level lines `altar x y z` (also adds a solid AABB) and `horde_spawn x y z`;
  rules in `horde.txt` (kinds by round, `boss` kinds on checkpoint rounds,
  health/damage growth, `max_alive`, `spawn_distance`). Horde enemies are
  appended after the level's own (`levelDemons_`), have `horde`/`hunt` set
  (awake wherever Grim is; `hunt_rush` in tuning.txt hurries them in from
  far off) and `damageScale`; beaten ones are erased each round, all of them
  when it ends (fireballs and `shotTarget_` are cleared then, since they hold
  demon indices). Interact is `Input::interactPressed` (LB / F). Falling,
  restart and reload end it. My calls: souls are kept whatever happens;
  `hordeBest_` lasts the session only (no saving yet). `testHorde`.
- Goblins (owner: Soul Goblin 15 health, 5 per hit; Soul Hobgoblin 30, 10;
  "the hobgoblin is just a bigger goblin": same bones, same moves). Ground
  swoop kinds; `hop=` sets the lunge's hop. The hobgoblin is the first
  skinned (armature + fused body) model: `blend_to_grim.py --merge` folds
  armature bones into engine bones and `--overlap W` puts each triangle on
  every bone weighted >= W at a corner, so rigid pieces overlap at joints.
  `soul_goblin_anims.py` writes both rigs from one set of pose functions
  (body movements scaled by height; bones a model lacks, like the
  hobgoblin's jaw, are skipped). The goblins' joints were found where
  pieces touch (scipy cKDTree over the two pieces' vertices). `testGoblins`.
- Red goblins: ground ranged kinds casting from the left palm (`muzzle`:
  the red goblin's `Socket_Fireball_Palm.L`; the red hobgoblin's
  `Fireball_Socket`, which `blend_to_grim.py` now picks up as it ends in
  `_Socket`, with a `hob_muzzle` bone on it). Poses `g_aim`/`g_cast` in
  `soul_goblin_anims.py` (`caster=True`). `testRedGoblins`.
- Skeleton refinement pass (owner, 2026-11-21: "refine the skeletons on
  what enemies we already have", starting with the Soul Bat). Soul Bat and
  red Soul Bat: 12 bones -> 22. Each wing: `wing_arm` (upper arm + the
  innermost membrane), `wing_hand` (wrist + thumb), `finger1..4` (all
  pivoting at the wrist, each carrying the membrane panel and hem behind
  it); each foot: `foot` (ankle + rear toe) and `toes` (front toes and
  claws). `soul_bat_anims.py`: `wings(..., fold=)` folds the fingers in the
  wing's plane like a fan (FINGER_FOLD / FINGER_TRAIL; 1 folded, a little
  below 0 spread), `toes(curl)`. testSoulBat checks the fold.
- Red Soul Bat (owner: "make the ranged attack look as seamless as possible",
  "switches to melee when the player gets too close", "5 second cooldown"):
  - its fireball is drawn growing in its mouth (muzzle socket) through the
    aim (scene_draw.cpp, ranged non-breath kinds in Windup), full size by the
    end, so it becomes the shot;
  - `spit_at=0.08`: at the end of the aim the `spit` animation starts *from
    the aim pose* and the shot leaves 0.08 s in, at the thrust's peak, from
    the muzzle's position then (`Demon::spitIn`);
  - the ranged cooldown is its own timer, `Demon::shotWait` (shot_cooldown=5);
    `d.cooldown` is only a short pause after a shot;
  - `melee_range=3.5`: in updateDemons a ranged kind latches `d.melee` when
    Grim is nearer than that (only in Chase), and drops it past +3 m; while
    latched it runs updateSwoop with the kind's swoop settings (windup=,
    lunge_*=, range=, bite=, recover=) and doesn't count as aiming;
  - a hit cancels a windup or a spit under way (hitDemon);
  - preview: `scene_preview <assets> redbat <prefix>` (SCENE_LEVEL=level1.txt).
  `testRangedBats` checks the cooldown, the launch at the peak from the mouth,
  and the switch to biting and back.
- Soul Hound and red Soul Hound skeleton: 16 bones -> 31 (owner: "Soul Hound
  next"). `body` (still the root, now the hips), `chest`, `neck` (the head
  hangs off it), `brow.L/R`, `tongue`, `tail`/`tail2`/`tail3`; each foreleg
  upper / lower (elbow) / `fore_wrist` / paw / `fore_toes`; each hind leg
  upper / lower (stifle) / `hind_hock` / paw / `hind_toes` (claws ride on
  the toes).
  - Body_TorsoAndNeck, Tail_CurledBody and the leg and paw meshes are each one
    piece in the .blend, so `parts_to_grim.py` gained `split` / `cut` /
    `place` rules: planes cut a mesh into sections on successive bones, and
    triangles within the overlap of a cut ride on both (torso 3 cm, tail 3 cm,
    wrist and hock 5 cm, toes 1.5 cm) so a bent joint overlaps rather than
    cracks. `place` puts small pieces (dorsal spines, tail spikes) whole in
    the region of their centre.
  - `soul_hound_anims.py`: the cats and bears still have the old 16-bone
    layout and share the pose functions, so every new bone is opt-in through
    `has(bone)` (in `legs`, `spine`, `tail`, `face`, and the branches in
    `run`/`windup`/`planted`). Their output files are byte-identical; keep
    them so until their own skeleton pass.
  - Fixed on the way (hounds only): the gallop folded each leg while it was
    planted instead of while it swung forward; the pounce crouch sank the
    forepaws 20 cm into the ground (now elbows tucked, forearms forward); the
    red hound's aim/spit stance lifted its forepaws 15 cm.
  - `testSoulHound` checks the 31 meshed bones on both, paws on the ground in
    the crouch and the spit stance, and the wrist tuck in the gallop.
  - Known: at the fullest hock fold a small sliver of the cut edge can show;
    the tail's lava stripe shows faint ticks where its two copies overlap.
- Soul Cat and red Soul Cat skeleton: 16 bones -> 34 (owner: "Now for the
  Soul Cat"). The hound's layout plus `ear.L/R` and a fourth tail section
  (`tail4`): the tail is a spiral (back from the hips, up behind, over the
  top, tip hooked forward), cut by three planes. The bone cuffs ride whole on
  the wrist or forearm by their centre (`place`).
  - `soul_hound_anims.py` now knows each bone's parent and has `plant(p, leg,
    side, (y, z), mid, toes)`: side-on forward kinematics plus a two-joint
    solver that puts a paw pivot exactly there, flat, for that model's own
    leg lengths (an out-of-reach target slides along the ground towards under
    the shoulder). The refined crouch (`windup`), the braced stance
    (`planted`: aim, spit, and the red cat's `breath`), the gallop (`run`:
    each paw on a path, flat while down, lifted in an arc while it swings)
    and the stalk (`sneak`) all place paws with it, for hounds and cats
    alike. It ignores roll and splay, so poses that use it keep those out.
  - New clip `sneak` (cats): belly low, head level, ears flat, tail low and
    long with the tip flicking, a diagonal-pair stride. `demonGait()` in
    enemies.cpp plays it while a behind=1 kind is stalking round to Grim's
    back (both the swoop and the ranged code), if the rig has it; otherwise
    `run`.
  - `face(..., ears=)`: 1 lays them flat back and out (crouch, stalk, breath).
  - The bears are still on the old 16-bone layout; their files are
    byte-identical.
  - `testSoulCats` checks the 34 meshed bones, paws planted in the crouch
    and the breath, two paws down at every moment of the stalk, the ears
    flattening, and that the cat slinks in game while going round.
- Soul Bears (owner's README: a forward charge into a bite, heavy left/right
  paw slashes; the red one fires exactly two fireballs from its back during
  the charge). Swoop ground kinds: the lunge is the charge (long
  lunge_time, looping `lunge` anim); `slash_range` makes it slash instead
  when Grim is near (`Demon::slash` 1/2 alternates; plays `slash_l`/`slash_r`
  from the windup; hits from the `claw_l`/`claw_r` sockets for
  `slash_damage`); `charge_shots` fire from `back_l`/`back_r`
  `charge_shot_at` seconds into the charge, aimed `charge_shot_spread` to
  each side of Grim (`Demon::chargeFired`). Health and damage are my calls.
  `testSoulBears`.
- Soul Cats (owner: they prefer to attack from behind, pouncing; a greater
  detection radius and senses than every other enemy; once they find their
  target they sneak behind for a sneak attack). DemonType `sense` (its own
  notice radius, plus hearing an engaged ally within 12 m: then 1.5x),
  `behind` (the swoop and ranged spot is `behindAngle()`: Grim's back,
  spread for several; wide (+3 m) and 0.85x speed while it is more than
  0.45 rad off; it only winds up once there, so facing it keeps it
  circling), `sneak` (bite multiplier when the bite lands on his back).
  The red cat's `breath`: at the end of its aim it sets `Demon::breathing`;
  `updateDemons` burns Grim in a cone (breath_range, breath_cone) from its
  `muzzle` while it lasts, a stun stops it; `scene_draw.cpp` draws the
  projectile model from the mouth stretched to the reach. Ranged `behind`
  kinds skip the stay-behind-the-melee rule (owner's later request).
  `testSoulCats` (senses, never close in front, strikes only from behind,
  sneak damage, facing it prevents attacks, breath from behind).
- Sockets are found by name with or without the model's prefix
  (`socketPart` in enemies.cpp): before this the hounds' `hound_bite` and
  `hound_muzzle` were not found and they bit/shot from their middle.
- Ground ranged kinds (the red Soul Hound): `updateRanged` flattens their
  movement and plays run/idle; `keepOnGround` does the rest. `testRedHound`.

## Gameplay hooks worth knowing

- `ReaperScene::hurtGrim(amount, from)` is the one way Grim takes damage
  (respects invulnerability after a hit, roll i-frames, god mode).
- `ReaperScene::hitDemon` is where Grim's hits land (damage, sparks, numbers).
- Enemy kinds come from `demons.txt`. A kind with `model=` uses its own rig
  (animations it can have: `fly`, `windup`, `lunge`, `hurt`); otherwise the
  stand-in demon, recoloured. `attack=swoop` runs `ReaperScene::updateSwoop`
  (circle, windup, lunge, recover; only the bite hurts, from the `bat_bite`
  or `bite` socket). Without it a demon hurts on touch. In packs, the first
  to engage leads; later ones flank (`attackRank`, slots relative to Grim's
  facing), `max_attackers` limits how many attack at once, and
  `demon_spacing` keeps them apart. `testSoulBatPack` checks all of that.
- `attack=ranged` runs `ReaperScene::updateRanged`; its comment lists the
  rules every ranged enemy must follow (the owner asked for that). Shots are
  `enemyShots`, moved and checked in `updateEnemyShots`, fired from the
  kind's `muzzle` socket, drawn with its `projectile=` model facing along
  their flight. A new ranged enemy needs only a model with a muzzle socket,
  `aim` and `spit` animations, and a `type` line. `testRangedBats` checks the
  rules.
- Adding an enemy: a parts rules file + `parts_to_grim.py` (or
  `blend_to_grim.py` if it has an armature), an animation script like
  `tools/soul_bat_anims.py`, then a `type` line in `demons.txt`. The Soul Bat
  is the worked example; `testSoulBat` in the tests shows what to check.
- Ground enemies (`ground=1 middle=` in `demons.txt`; the Soul Hound is the
  first) use the same swoop code as the bats. `d.pos` is the hound's middle;
  `demonRoot()` draws the model from its feet. In `updateDemons`,
  `keepOnGround` runs after every move (including stun pushes): walls via
  `world.moveBox`, y snapped to the ground + `middle * size`, plus a hop arc
  while it lunges. The lunge aims flat. It plays `run`/`idle` instead of
  `fly`, with `animSpeed` following how fast it moves. Spacing and
  `attackRank` only count enemies in the same layer (ground with ground),
  which is how hounds run under bats; `max_attackers` is still shared.
  `testSoulHound` checks hits to kill, staying grounded, bite damage and
  running under a bat. Preview: `scene_preview <assets> hounds <prefix>`.
- F1 debug readout, F2 god mode (no damage to Grim) for testing damage output,
  F3 Hara on or off.
- Controls (platform layer): A jump, X light, Y heavy, B dodge, RT fireball
  (read as a button and as an axis, since pads report triggers differently).

## Playable build (Windows)
- `tools\package_windows.bat` (owner: "make me a playable build"): finds
  Visual Studio with vswhere, runs vcvars64, configures the `x64-release`
  preset (reusing an already-downloaded raylib through
  FETCHCONTENT_SOURCE_DIR_RAYLIB, so it works offline), builds `grim`, and
  assembles `out\Grim\` = grim.exe + a copy of `assets\` (about 1.1 GB, most
  of it enemy meshes). That folder runs anywhere.
- `main.cpp` looks for `assets\platformer\tuning.txt` beside the exe first,
  then falls back to ASSETS_DIR (the source folder, for live edits).

## No stand-ins; The Cell empty until the altar
- Owner: "the filler enemies are still in the game" and "make it so the
  enemies in the arena only spawn when the player interacts with the alter".
- `brute`, `wraith`, `tyrant` are deleted from demons.txt, horde.txt and the
  levels. 12 kinds remain, all with models. The stand-in model (demon.txt,
  `standIns_`) stays only as a fallback for a new kind without `model=`.
- `the_cell.txt` has no `demon` lines: the arena is empty at load and after a
  horde ends. Horde mode is the only thing that puts enemies in it.
- Horde boss: `boss soul_bear_red` (8 souls), with `boss_health 3` (new
  setting: a boss's health x3 on top of the per-round growth). The queue now
  carries `HordeEntry {type, souls, boss}` from `hordeRoundEntries(round)`
  (`hordeRoundTypes` still gives just the kinds), so a kind that is both an
  ordinary enemy and the boss gets the right souls and health for each.
- `level1.txt` (test level only, not reachable in the game): brutes became
  red Soul Bats, wraiths Soul Bats, the tyrant a Soul Bear (20 health) on the
  top platform. Touch damage (kinds with neither swoop nor ranged) no longer
  applies to any real kind; `testCombat` makes the Soul Bat a toucher to keep
  covering it.
- scene_preview: `ensureKind(name, n)` turns spare level enemies into a kind
  a scenario needs (cats, bears, hounds); run those with
  SCENE_LEVEL=level1.txt. The horde scenario still uses the_cell.txt.

