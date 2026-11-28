# Design

Written 2026-11-15. Read this first when picking the project up again.

## Intent

An engine the owner fully owns and can grow from game to game, the way
Bethesda grew the Creation Engine: a stable core, systems that can be swapped
one at a time, and game content kept as data. Small games built on it should
later be launchable inside a bigger game as minigames, as PS2-era games did.

The first game is **Grim**, a 3D platformer in the spirit of Ratchet & Clank
and Jak and Daxter. Grim is the son of Death.

Game and story as given by the owner so far:
- Demons eat the souls of the dead and carry them inside. Grim kills demons
  to free those souls, then collects them.
- Souls are currency. Grim spends them on upgrades from his dad, Death.
- Stage one of level one is Death's apartment. Death kicks Grim out so he can
  learn the family business.
- The idea that demons hold souls is introduced by a scripted scene of a demon
  eating a soul.

## Goals

- Own C++ engine, tested by the owner on a Windows PC (Ryzen 7 3700X, RX 7600).
- Rayman-1-style animation: characters are separate floating pieces animated
  by listing where each piece sits over time.
- Content editable as text while the game runs.
- Each game is a self-contained scene another game can launch.

## Not goals yet

Editor tools, skinned (bendy) character models, sound, slopes, online play.

## Approaches considered

1. **Own engine in web tech (TypeScript).** Fastest to iterate and the
   assistant could run it. Rejected by the owner in favour of C++.
2. **Own engine in C++.** Chosen. Closest to how console engines are built and
   the owner tests it directly. Costs: needs build tools installed, and the
   assistant cannot open a window to see the result.
3. **Build on Godot.** Fastest route to a large 3D game, but the core would
   not be the owner's.

The project began as a 2D Rayman-like and was changed to 3D by the owner
before any code was written.

## Decisions made by the assistant (open to change)

- **raylib, not SDL,** for window, 3D drawing and input. It is downloaded by
  CMake at build time. It is confined to `engine/platform/`, so it can be
  replaced without touching the core or any game.
- **Three layers.** `engine/core` has no graphics dependency and is unit
  tested headless. `engine/platform` implements the core's `Renderer`
  interface and fills in `Input`. Games use only the core.
- **Fixed 120 Hz simulation step** with interpolated drawing, so gameplay is
  identical at any frame rate.
- **Own line-based text format** for data (`engine/core/datafile.h`) to avoid
  a JSON dependency. Files hot-reload every half second.
- **Box-only collision.** The level and the character are axis-aligned boxes.
  Simple and reliable, but it means no slopes or rotated platforms yet.
  Moving platforms are in: still axis-aligned boxes, travelling a path
  (see below). Slopes are not.
- **Demons hover at a home spot and fly straight at Grim** when he comes
  close. Touching one knocks Grim back; there is no health or death yet.
- **The scythe hits everything in reach inside an attack's arc** during its
  hit window (both set per attack in `attacks.txt`). Each demon has a soul count and a hit count in the level file.
- **Freed souls fly to Grim by themselves,** so none can be stranded in mid-air.
- The current level is a graveyard test yard, not a story stage.
- **Grim's model comes from the owner's Blender file** (`Grim_Reaper.blend`,
  a floating-parts character on a 31-bone armature, about 216,000 triangles,
  colour-only materials). Blender files cannot be loaded by raylib, so
  `tools/blend_to_grim.py` reads the .blend directly (no Blender needed) and
  writes `grim.mesh`: one rigid mesh per bone, vertex colours from the
  materials' viewport colours, flame materials marked as glowing.
- **Bones are translation-only frames at rest.** Each bone's frame sits at its
  head with the character's axes, so an animation key's rotation is simply
  "turn this joint by these degrees" in character space terms.
- **Two scythes.** Grim's Scythe (`scythes/grim_scythe.txt`) is the owner's
  model from `Grim_Scythe.blend`: 3 bones (`weapon_master`, and
  `pendant_swing`/`ribbon_swing` for a dangling hourglass charm and ribbon)
  plus two grip sockets. Death's Scythe (`scythes/deaths_scythe.txt`) is the
  first scythe, built from engine shapes, kept at the owner's request. Both hang
  off the `scythe` joint in Grim's right fist; `grim.txt` includes one of them.
  Death's Scythe has stand-in joints with the same names so the same
  animations work with either.
- **Combos** (owner's request: "light, light, light; light, light, heavy; and
  heavy, heavy"). `attacks.txt` holds every attack (time, hit window, when the
  next may begin, damage, reach, arc, lunge, launch) and the chains between
  them, so the combo tree is data. Presses during an attack are remembered and
  start the next attack at its `next_from` point; a press within
  `combo_window` seconds after an attack ends also continues. Attacks plant
  Grim (only a short lunge forward) and turn him toward the nearest demon: the
  way the stick points if held, otherwise any in reach.
- **Six attack animations**, each ending where the next in its combo begins:
  light_1 forehand, light_2 backhand, light_3 spinning sweep, light_heavy
  rising launcher, heavy_1 the Metropolis arc, heavy_2 up and over into a chop.
  The owner's references (Death in Metropolis, a real mower, a silhouette
  mowing loop, a game reaper) set the look: high wind-up over the right
  shoulder, descending arcs that end low, wide planted stance, the turn coming
  from the hips. Feet are planted by two-bone leg reaching.
- **Every attack cuts edge first** (owner's request): the blade faces the way
  it moves, is held in its strike direction during wind-ups, and where a combo
  changes direction Grim twirls the scythe in his hands during the first
  moments of the next attack (`after`/`settle` in `grim_anims.py`).
- **Hands slide along the shaft** (owner's request, after the references):
  each attack has a `hands` track giving where each fist holds the shaft over
  time. Apart for power in wind-ups, the top hand sliding down to the bottom
  one through the strike (as with an axe), back up for control; both gathered
  near the butt in the spin. Tested: both fists stay on the shaft, inside its
  ends, never overlapping, and actually slide; feet stay put; the blade
  travels edge first in every hit window and never goes under the floor.
- **Clean arms** (owner's request: arms looked janky crossing). Elbows point
  down and slightly out in the chest's own frame, so they turn with him. The
  attack poses were tuned (a search over each designed moment) so that the
  forearms pass each other rather than through, the fists stay off the chest,
  the elbows stay open (no tighter than about 65 degrees, averaging 105-120)
  and do not tuck behind the shoulders, and the hands stay in front of the
  chest as he turns. The blade direction may turn at most 30 degrees a key, so
  a nearly still scythe cannot spin the hands; the backhand's twirl goes under
  the shaft, which keeps the forearms apart. Tested in core_tests.
- **Health and damage.** Grim has 100 health. `hurtGrim` is the one way he
  is hurt: health down, knocked back, a short flinch (`hurt` animation), then
  `hurt_invulnerable` seconds of flicker. Hit feedback: a red splash of
  particles, a red tint on Grim, a red flash round the screen edge, a short
  freeze (hit stop), camera shake, a red damage number. At zero health he
  bursts and respawns at the start with full health. F2 is a god mode for
  testing. Grim's own hits: sparks, a white flash on the demon, a damage
  number (gold for heavies) and the demon's health bar.
- **Enemy kinds** in `demons.txt`: health, damage, speed, size, and
  optionally `model=` (its own rig file) and `attack=swoop` with its timing.
  Kinds without a model use the stand-in demon, recoloured, and hurt on touch.
- **Soul Bat** (owner's model, `Soul_Bat.blend`): the weakest enemy, a flying
  biter. 2 health, so two light hits or one heavy kill it (owner's rule). It
  circles Grim at head height about 3 m off, rears back for 0.45 s (the
  warning), lunges at 9 m/s and bites; only the bite hurts, measured from its
  `bat_bite` socket to Grim's body. Then it backs off and circles the other
  way. A hit breaks off its attack. It does not attack while Grim cannot be
  hurt (just hit, rolling, god mode).
- **Packs** (owner's request): the first bat to go for Grim leads and attacks
  from where it is; each later one (by the order they joined the fight,
  `attackRank`) takes a flanking spot relative to Grim's facing: left, right,
  behind, back corners, front corners, then a wider second ring. They swing
  wide round the others on the way, and only lunge from their spot. At most
  `max_attackers` (2) wind up or lunge at once; they keep `demon_spacing`
  apart. The level has packs of 4, 3 and 6 on top of the original 12.
- **Soul Hound** (owner's model, `Soul_Hound.blend`): a ground enemy with the
  Soul Bat's attack (owner: "the same attack behavior as the bats"): circles,
  flanks in packs, warns (a crouch, jaw open) and pounces; only the bite
  hurts. 3 health, so three light hits or two heavies (owner's rule; heavies
  do 2–3, so a lone second-of-combo heavy on a fresh hound would kill it).
  14 damage, more than the bat's 8 (owner: more damage). It runs under bats
  (owner's request): flyers and ground enemies do not push each other apart.
  Walls stop it; it hops a little as it pounces.
- **Ranged enemies** (`attack=ranged`; the red Soul Bat is the first, from
  `Soul_Bat_Red.blend`, with its modelled fireball). The rules every ranged
  kind follows (owner: "make sure all ranged enemies follow these rules"):
  hang back (`keep`, and always 2 m further out than the furthest melee enemy
  fighting Grim, on the same side as them, so they are behind the pack); back
  off faster than they close in; spread sideways by rank; warn (`aim`) before
  each shot; shoot straight at where Grim is (no leading, so moving or rolling
  dodges); at most `max_ranged_attackers` aim at once; `shot_cooldown`
  between shots (the red bat: 5 s; owner's ask); a kind with `melee_range`
  (the red bat: 3.5 m) bites instead while Grim is that close; a hit breaks off the aim; they wake from further off and
  when their pack does. Shots hurt Grim on contact (passing through him while
  he cannot be hurt), burn out on walls and after `shot_life`, and a scythe
  swing in its hit window cuts them (my addition: easy to remove in
  `updateEnemyShots`).
- The stand-ins (brute, wraith, tyrant) are removed (owner: "the filler
  enemies are still in the game"). Every kind has its own model; the
  stand-in model (demon.txt) is only a fallback for a new kind without one.
- **Hara**, Grim's sidekick (owner's design, from `Hara.blend`; Jak and
  Daxter / Ratchet and Clank as references): a small bone dragon who rides on
  Grim's shoulder and spits fireballs (RT) as his ranged attack. She is a
  separate model drawn on his torso bone, so either character can appear
  without the other. She sits on his left shoulder: on the right, the scythe
  in his right hand passed through her even standing still. She rests draped
  over his shoulder like a cat (body down his back, front paws and head over
  the top) and stays put during attacks (the owner did not want her dodging;
  the launcher and heavy 1 brush her head), hops off and back during rolls, flinches
  when he is hit, and turns to face what she shoots. Fireballs aim at the
  nearest demon ahead, steer a little, do 1 damage, and fire every 0.4 s while
  RT is held. Her model has no armature, so `tools/parts_to_grim.py` builds
  her bones from `tools/hara_parts.txt`.
- **Smoothness pass:** every moving thing and every animated pose is drawn
  between fixed steps (smooth at any refresh rate); far models draw lighter
  copies whose missing detail is under a pixel (about 3.65M triangles a frame
  at level start became about 0.5M); data reloads no longer re-upload models
  (they used to leak graphics memory on every save); frame time is snapped to
  the monitor's refresh when close; the in-memory copy of uploaded meshes is
  freed; a Release build preset.
- **Look:** soft wrapped sun shading, a cool lavender rim light (lifts Grim's
  black hoodie off dark backgrounds), glowing parts flicker gently, distance
  fog into the sky colour, ground shadows under enemies.
- **Animation pass:** Grim's idle is a layered loop (two breaths, a weight
  shift, a glance) instead of two poses rocking; Soul Bats beat their wings
  like bats (fast down stroke, folded slower up stroke, follow-through);
  Hara glances round while resting.
- **Dodge roll** ends the moment his feet are back on the floor: the tucked
  spin stops at 292 degrees (where the model's feet meet the ground; a full
  turn lifted them off again and he landed twice), then the landing squash.
  0.38 s at 12.5 m/s, about the same distance as before.
- **Dodge roll** on B / Shift: `roll_speed` for `roll_time`, invulnerable
  from `roll_safe_from` to `roll_safe_to`, can cancel an attack after its hit
  window, and an attack pressed mid-roll comes straight out of it. The roll
  animation spins Grim's tucked ball about its own centre (measured from his
  model) so it rolls along the ground; the scythe lies along the roll's axis
  and turns in his fist, so it never sweeps through the floor.
- **Jump** (A / Space): take-off, rise, knee tuck, then a falling loop and a
  landing squash with feet planted. The double jump keeps its forward flip.
- **Preview tools:** `rig_preview` draws any animation; `scene_preview` runs
  the real game scene with scripted input (hurt, roll, hit, kinds) and saves
  frames. Both use `tools/soft_renderer.h`.
- **Controller:** any controller slot, round stick deadzones, D-pad movement.
  Light X, heavy Y (owner's request), jump A.
- **The swing is two-handed** (owner's request). His right hand slides up to
  the secondary grip and his left takes the primary one, as a right-handed
  batter holds a bat: in a right-to-left swing the back hand is the top hand.
  In the other animations he holds the scythe in his right hand at the primary
  grip. The swing is defined as a few designed moments (`SWING` in
  `grim_anims.py`: shaft direction, right-fist position, twist, lean); the
  script blends between them and solves both arms by two-bone reaching every
  0.015 s, so both fists stay on the shaft (tested: within 12 cm, typically
  under 4). Floating limbs may stretch up to 25% to reach; the swing uses 14%.
- **Rotations blend as quaternions.** Keys are written in degrees, but the
  engine turns them into quaternions when loading, so a blend always takes the
  short way round even when two keys describe similar poses with very
  different angles.
- **Animations are generated** by `tools/grim_anims.py` from direction-based
  poses, so they are easy to adjust and always use the engine's exact
  rotation order. The swing is a horizontal sweep from Grim's right to his
  left, blade leading. Hits count from 25% to 65% of the swing, which is when
  the blade crosses his front; the animation stretches to `attack_time`.
- **`rig_preview`** draws any animation to an image using the engine's own
  animation code and a software renderer. It is how the assistant checks
  poses without a screen.
- **Moving platforms.** A level can list a solid slab that travels a path
  of points and back, waiting at each point. Grim stands on it and is
  carried; a jump leaves it and keeps its sideways (and upward) speed; it
  cannot push him through a wall or a ceiling. Bobby's calls: it ping-pongs
  rather than looping, pauses at every point, only Grim rides (enemies
  collide but are not carried), and it freezes while the game is waiting
  (a hit, the horde choice, a fade, Grim dead). The one in the game so far
  is in the old graveyard test level only, so the hub and The Cell are
  unchanged. Slopes are still not built.

## Death's Bungalow (main hub)

The owner's map (`deaths-bungalow.blend`): a tropical island at sunset with
five areas: the rest bungalow, soul restoration, the vendor, the memory wall
and the portal dock. The game starts here. Owner: the portal is how Grim
reaches The Cell, and is the only destination for now. Assistant's calls:
walking into the portal travels (no button); The Cell's entry gate brings
him back to the end of the dock; a short fade; souls and wounds go with him;
he starts facing the bungalow. The other areas are scenery until their
systems exist (Death's upgrades, a shop, missions). The island has no
collision mesh, so its ground is a height map made from the model (see
AGENTS.md); its lamps are not used (no point lights yet) and its text signs
are not converted.

## The Cell (training area)

The owner's map (`the_cell.blend`): a round arena 72 m across, 8.7 m walls,
a vaulted roof, torches, alcoves, crates and cages, a seal in the middle. It
is the only playable map so far and the level the game loads. Owner's plan
(2026-11-19): it is the **training area**, where Grim practises combat, reached
from the main **Hub** (not built yet), and it will have a **horde mode**
(built: see below). For now it holds the same 35 test enemies as the graveyard, plus two red Soul Hounds
(packs of Soul Bats with hounds and red bats behind them, the stand-ins),
set in groups a little inside its enemy markers. The map file says no
gameplay comes with it; the markers (player_start, enemy_00..07,
entry_gate, reset_station, training_center) are what the game can hook on to.

Decisions made by the assistant: the map is drawn as one static model at
full detail (no distant copies: some of it is always near the camera);
collision is the map's own `COL_` mesh read as upright solids, with movers
round seen from above so they slide along the curved wall; the camera comes
in in front of walls; Grim starts facing the middle (`spawn ... 180`). The
torch lamps in the .blend are not used yet (the renderer has no point
lights), and the vault has no collision (nothing can reach it).

### Horde mode

Owner's design (2026-11-19): it starts when the player uses an altar in the
middle of The Cell (a stand-in altar of blocks for now); the player can end
it after every 10 rounds, or play on to the final round, 100.

Assistant's calls (open to change, all in `horde.txt` / `tuning.txt`):
enemies come in at the eight enemy markers, never the ones within 12 m of
Grim, at most 14 at once, and hunt him (hurrying while more than 14 m off);
round 1 is three Soul Bats, and hounds (round 3), red bats (5), red hounds
(7), goblins (6), cats (10), hobgoblins (12), bears (18) and the red ones
join, more of each every round; the boss, a red Soul Bear with `boss_health`
(3x) health worth 8 souls, comes on every 10th round (one more every 30
rounds); The Cell has no enemies of its own: it is empty until the altar
(owner: "enemies in the arena only spawn when the player interacts with the
altar"); +3% health and +1%
damage per round; 3 s before round 1 and 4 s between rounds; the choice
pauses the game (A keep going, B end); falling ends the run; souls collected
are kept however it ends; the best round is remembered until the game closes.

### Soul Goblin and Soul Hobgoblin

Owner's models and numbers: the Soul Goblin has 15 health and deals 5 per
hit; the Soul Hobgoblin 30 and 10, and is "just a bigger goblin", so it has
the goblin's bones and moves. Assistant's calls: both are ground melee with
the Soul Bat's pack rules; the warning is the claw drawn back, then a
springing slash; the hobgoblin is 0.85 of its model's size (about 2.35 m,
Grim is 1.8) and a little slower. Note: Grim's light hits do 1 and heavies
2 or 3, so a goblin takes about 15 light hits; worth revisiting with the
damage numbers.

### Skeleton refinement (in progress)

Owner (2026-11-21): refine the skeletons of the enemies we already have,
starting with the Soul Bat. Done: both Soul Bats (each wing an arm, a wrist
and four fingers that fan open on the down stroke and fold on the up
stroke; front toes that clench as it bites).

### Soul Bear and red Soul Bear

Owner's models and README: a forward charge into a bite and heavy left/right
paw slashes; the red Soul Bear fires exactly two fireballs from its back
during the charge (they travel forward, upward and outward). Assistant's
calls: it circles at 6.5 m and rears (the warning) before charging in a
straight line (dodgeable); it slashes instead when Grim is within 2.6 m,
alternating paws; the back fireballs are aimed 1.3 m to either side of Grim,
so a sidestep out of the charge meets one; health 20, bite 12, slash 9,
fireballs 8; about 1.7 m tall.

### Soul Cat and red Soul Cat

Owner's models and design: the Soul Cat prefers to attack from behind,
pouncing on its target; it has a greater detection radius and senses than
every other enemy; once it finds its target it sneaks behind it for a sneak
attack. The red Soul Cat is its fire-breathing ranged version (the flames
come from its mouth). Assistant's calls: they notice Grim at 18 m (others 9)
and hear a fight within 12 m; they circle wide, slower, out of his sight;
a hit on his back does 1.5x; if he keeps facing one it never attacks; the
red cat sneaks behind him too (rather than hanging back behind the melee
enemies) and breathes a 5 m cone of fire for 0.9 s; health 8 and damage 8
(pounce) / 6 (breath), quick (5.2 / 4.8 m/s).

### Red Soul Goblin and red Soul Hobgoblin

Owner's models (`Soul_Goblin_Red.blend` with its README: fireballs from the
raised left palm; `red-soul-hobgoblin.blend`: a firecaster casting from its
left hand, with its own fireball). Assistant's calls: they follow every
ranged rule on the ground; the same health as the goblins and the same
damage per fireball as the goblins' per hit (15/5, 30/10); the red goblin
throws the red enemies' shared fireball, the red hobgoblin its own bigger
one; the red hobgoblin has the hobgoblin's bones and joint overlap.

### Red Soul Hound

Owner's model (`Soul_Hound_Red.blend`): the ranged, fireball-spitting
variant of the Soul Hound. It follows every ranged rule (as the red bat
does) on the ground. Assistant's calls: 3 health like the Soul Hound, 14 per
fireball, keeps 9 m off, 0.7 s aim.

## How the pieces fit

- `Engine` (engine.h) owns a stack of `Scene`s and the fixed-step loop.
  Pushing a scene pauses the one below: this is the minigame hook.
- `CollisionWorld` (collision.h) moves a box through solid boxes and upright
  solids (a map's collision, from its `COL_` meshes).
- `Character` (character.h) is the run/jump/double-jump controller. All of
  its numbers live in `CharacterTuning`, loaded from `tuning.txt`.
- `Rig` and `Animator` (partanim.h) load and play parts-based animation.
- `OrbitCamera` (orbit_camera.h) is the third-person camera.
- `ReaperScene` (games/platformer) is the game: loads the level, runs Grim,
  the scythe, demons and souls, and draws through `Renderer`.

## Verification status

- Core and game logic: 752 automated checks pass on Linux with g++ 13.
- The first version built and ran on the owner's Windows PC with Visual
  Studio (2026-11-19) and felt smooth.
- The mesh drawing added to `raylib_platform.cpp` afterwards (vertex colours,
  uploaded meshes, glowing surfaces) is syntax-checked here but has not yet
  been run on the PC.

## Next steps, in rough order

1. Tune feel with the owner: jump, speed, camera, scythe. Check the new
   model and swing in the real renderer.
   Art direction given by the owner: Maximo (PS2): chunky spooky-cartoon
   characters, dark blue-green moonlit scenes, fog. Next art steps: a mood
   pass (palette, fog, moonlight) and models for demons and scenery.
2. Real enemy design (attacks with wind-ups, ranged demons, a boss). A blade
   trail for attacks, and sound.
3. Scripted scenes (camera and characters following a script), used first for
   the demon-eats-a-soul introduction.
4. Death's apartment as stage one, with Death kicking Grim out. Needs:
   dialogue boxes, a non-player character, and a stage exit that loads the
   next level file.
5. Death's upgrade shop: spend souls on upgrades, and save progress to disk.
6. Slopes (moving platforms are in; the camera keeps out of walls).
   The Cell: the door to the Hub, torchlight, the altar's model.
7. Sound and music.
8. A second tiny game launched from inside Grim, to prove the minigame hook.
9. A level editor, and loading models for scenery and other characters.
