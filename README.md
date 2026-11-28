# GameEngine

Your own C++ game engine, with its first game: **Grim**, a 3D platformer where
Death's son kills demons with his scythe to free the souls inside them.

## One-time setup (Windows)

1. Install **Visual Studio Community** (free) from https://visualstudio.microsoft.com/
2. In the installer, tick **Desktop development with C++** and install.

## Build and play

**For smooth play, pick "x64 Release" in the configuration dropdown at the top
of Visual Studio** (next to the green play arrow) before building. The Debug
build is for hunting bugs and runs much slower. The Release build puts
`grim.exe` in `out\build\x64-release\`.


1. Start Visual Studio and choose **Open a local folder**. Pick this folder.
2. Wait for the Output pane to say CMake generation finished. The first time
   it downloads raylib, which needs an internet connection and takes a minute.
3. In the toolbar's **Select Startup Item** dropdown, pick **grim.exe**.
4. Press **F5**.

### A copy to play anywhere

Double-click `tools\package_windows.bat`. It builds the Release game and puts
it, with everything it needs, in `out\Grim\`: run `out\Grim\grim.exe`. That
folder can be copied or zipped to another Windows PC (about 1.1 GB). Run the
script again after changes to refresh it.

To run the automated tests, pick **core_tests.exe** in the same dropdown and
press Ctrl+F5. It should print `0 failed`.

## Controls

| Action | Keyboard and mouse | Controller (Xbox names) |
|---|---|---|
| Move | WASD or arrows | Left stick or D-pad |
| Look | Mouse | Right stick |
| Jump, double jump | Space | A |
| Light attack | Left click or J | X |
| Heavy attack | Right click or K | Y |
| Dodge roll | Shift or L | B |
| Hara's fireball (hold to keep firing) | E or middle click | RT |
| Use (the horde altar) | F | LB |
| Restart | R | Start (Menu) |
| Debug readout | F1 | Back (View) |
| God mode (Grim takes no damage, for testing) | F2 | |
| Hara on or off (for testing Grim alone) | F3 | |
| Free the mouse | Tab | |
| Quit | Esc | |

Any controller Windows recognises works (Xbox, PlayStation, and most others);
on a PlayStation pad, X is Square and Y is Triangle. The on-screen hints switch
to whichever you used last.

### Hara

Hara, Grim's little bone dragon, rides on his left shoulder (his right hand
holds the scythe) and spits fireballs on RT. Each fireball flies at the
nearest demon roughly ahead of Grim (or where the stick points) and steers a
little to hit flying demons; with nothing to aim at it goes straight ahead.
Holding RT keeps her firing. Each fireball does 1 damage: a Soul Bat takes
two, a Soul Bear twenty. She rests draped over his left shoulder like a cat:
her body down his back, her front paws and head over the shoulder. When Grim
rolls she hops off, over him, and lands back on. Her settings (where
she sits, her size, fireball speed, damage and rate) are under "Hara" in
`tuning.txt`.

She is her own model, not part of Grim's, so the game can have Grim without
her (F3 switches her off to try it) and, later, Hara without Grim.

### Health and damage

Grim's health bar is top left. Demons hurt him when they touch him; after a
hit he flashes and cannot be hurt again for a moment. If his health runs out
he is back at the start, full health, after two seconds. The dodge roll
(B) passes straight through demons: he cannot be hurt for most of it. It can
also cut off the end of an attack once the blade has passed.

Numbers float up from whoever is hit, and demons you have hit show a health
bar. The kinds of enemy, weakest first:

| Looks | Kind | Health | Hits Grim for |
|---|---|---|---|
| Soul Bat (your model) | soul_bat | 2: two light hits or one heavy | 8 per bite |
| Red Soul Bat (your model) | soul_bat_red | 2 | 10 per fireball |
| Soul Hound (your model) | soul_hound | 3: three light hits or two heavies | 14 per bite |
| Red Soul Hound (your model) | soul_hound_red | 3 | 14 per fireball |
| Soul Goblin (your model) | soul_goblin | 15 | 5 per hit |
| Soul Hobgoblin (your model) | soul_hobgoblin | 30 | 10 per hit |
| Red Soul Goblin (your model) | soul_goblin_red | 15 | 5 per fireball |
| Red Soul Hobgoblin (your model) | soul_hobgoblin_red | 30 | 10 per fireball |
| Soul Cat (your model) | soul_cat | 8 | 8 per pounce, 12 on Grim's back |
| Red Soul Cat (your model) | soul_cat_red | 8 | 6 per breath of fire |
| Soul Bear (your model) | soul_bear | 20 | 12 per charging bite, 9 per paw slash |
| Red Soul Bear (your model) | soul_bear_red | 20 | the same, and 8 per back fireball |

The **Soul Bat** flies at head height, circling a few metres off Grim. When
it rears back with its wings up and jaw open, it is about to lunge: roll
(B) out of the way, or hit it first, which breaks off the attack. Only its
bite hurts; touching it does not. (The stand-ins, brute, wraith and tyrant,
are gone: every enemy in the game now has its own model. A new kind added to
`demons.txt` without a model is drawn as the stand-in until its model
arrives.)

Soul Bats hunt in packs. The first one to go for Grim attacks from where it
came; every one that joins after it flies round to flank him: his left, his
right, behind him, then the corners (from where he is facing, so they move
round as he turns). Only two attack at once (`max_attackers` in
`tuning.txt`); the rest circle and wait their turn, and they keep apart
(`demon_spacing`). The test level (`level1.txt`) has packs of four, three
(with a red Soul Bat) and six.

The **Soul Hound** fights like a Soul Bat on the ground: it circles Grim a
few metres off, packs flank him the same way, and only its bite hurts. Its
warning is a crouch with its jaw open, then it pounces. It bites harder than
a bat (14). Walls stop it, it gallops while it runs and growls while it
waits, and it does not crowd the bats, so it runs underneath them. Hounds
share the two attack turns with the bats. Five run with the packs in the
level.

The **Soul Goblin** and the **Soul Hobgoblin** (a bigger goblin that moves
the same way) fight on the ground with the Soul Bat's pack rules: they circle,
flank, and take turns. The warning is the claw drawn back over the shoulder;
then it springs and slashes. Three goblins and a hobgoblin wait to Grim's
right in The Cell; in the horde, goblins join from round 6 and hobgoblins
from round 12.

The **Soul Bears** are heavy brawlers. A bear circles Grim at a distance,
rears and roars (the warning), then charges him in a straight line and
bites at the end of it: step aside. Up close it slashes with a forepaw
instead, left and right in turn, raising the paw first (the warning). The
**red Soul Bear** does the same, and as it charges exactly two fireballs
leave its back, aimed to either side of Grim, so stepping out of the
charge's way is no escape (rolling through it is). A pair stands to the
right of the far end of The Cell; in the horde, bears join from round 18
and red bears from round 22.

The **Soul Cats** are stalkers. They notice Grim from 18 m (twice as far as
anything else) and hear a fight near them; once they have found him they
sneak round, wide and out of his sight, to get behind him, and only strike
from there: the Soul Cat crouches and pounces on his back (a sneak attack:
half as much again), the **red Soul Cat** draws breath and breathes fire on
it (5 m, a cone he can step out of). If he turns to face them they circle
round again. A pair waits in the far back-left corner of The Cell; in the
horde, cats join from round 10 and red cats from round 14.

The **red Soul Goblin** and **red Soul Hobgoblin** throw fireballs and follow
the ranged rules below. The warning is the left palm raised at Grim; the
fireball leaves it (the hobgoblin's is its own, bigger fireball). One of each
stands behind the goblins in The Cell; in the horde, red goblins join from
round 9 and red hobgoblins from round 16.

The **red Soul Hound** is the hound's ranged variant: on the ground, it
follows the ranged rules below like the red bat, plants its feet and raises
its head with its jaw open (the warning), then spits a fireball. Two hang
back behind the packs in The Cell.

The **red Soul Bat** is the ranged variant. It follows the rules every ranged
enemy follows:
- it hangs back, about 8 m from Grim and always further out than the melee
  enemies fighting him, and backs away if he comes at it;
- ranged enemies spread out sideways rather than lining up;
- before each shot it rears back with its jaw open (the warning) while a
  fireball swells in its mouth; then it thrusts its head forward and lets that
  same fireball go, straight at where Grim is, so moving or rolling (B) dodges it;
- only two aim at once (`max_ranged_attackers` in `tuning.txt`); the red bat
  shoots at most once every 5 seconds (`shot_cooldown=5`);
- if Grim gets within 3.5 m of a red bat (`melee_range=`), it fights like a
  Soul Bat: it rears back, dives and bites. Once he is well clear (3 m past
  that) it goes back to shooting;
- hitting it breaks off its aim, and a scythe swing cuts a fireball out of the
  air;
- it joins in when its pack does, and sees Grim from further off.
Five red bats hang back behind the packs in the level.

Light attacks do 1 damage, heavies 2 or 3 (see `attacks.txt`).

### Combos

| Presses | What Grim does |
|---|---|
| Light, light, light | forehand sweep, backhand sweep, spinning sweep that hits all round |
| Light, light, heavy | two sweeps, then a rising launcher that knocks demons up |
| Heavy, heavy | the great descending arc, then up and over into an overhead chop |

Press the next attack any time during the one before; it follows as soon as it
can. A press just after an attack ends still continues the combo. Heavies hit
harder and take longer. Attacks turn Grim toward the nearest demon (the way the
stick points, if it is held).

## Change the game without rebuilding

Everything in `assets/platformer/` is a text file the running game reloads
when you save it:

- `tuning.txt` : how Grim moves and how the demons behave
- `attacks.txt`: every attack's timing, damage, reach and arc, and which attack
                 follows which in a combo
- `demons.txt` : the kinds of enemy: health, damage, speed, size, colours,
                 and optionally their own model and the swooping attack's timing
- `enemies/`   : enemy models and animations: `soul_bat/`, `soul_bat_red/`,
                 the red bat's `fireball/` (made by `tools/soul_bat_anims.py`)
                 `soul_hound/`, `soul_hound_red/`, `hound_fireball/`
                 (made by `tools/soul_hound_anims.py`) and `soul_goblin/`,
                 `soul_hobgoblin/` (made by `tools/soul_goblin_anims.py`)
- `deaths_bungalow.txt`: the main hub, where the game starts: Death's
                 Bungalow (your map). Walk into the portal at the end of the
                 dock to go to The Cell.
- `the_cell.txt`: The Cell, the training arena (your map), with horde mode:
                 which map and collision it uses, where Grim starts, the
                 enemies. Its entry gate leads back to the hub.
                 `tuning.txt`'s `level` line picks the level the game starts
                 in; `level1.txt` is the old graveyard with its climb.
- A stage exit is a line in a level, `exit x y z radius LEVEL`. Walk into
  it and the game loads that level file (a short fade). Souls you have
  collected, and your health, come with you. `stage_exit_a.txt` is an
  opt-in test room the game does not load on its own: set `tuning.txt`'s
  `level` line to `stage_exit_a.txt`, walk forward to the pale posts, and
  you fade into `stage_exit_b.txt`. Set the line back to
  `deaths_bungalow.txt` when you are done. Death's Bungalow and The Cell
  do not have one of these yet.
- `maps/`      : map models and their collision (`the_cell/`)
- `horde.txt`  : horde mode's rounds
- `grim.txt`   : Grim's skeleton, which scythe he carries, and his animations
                 (made by `tools/grim_anims.py`)
- `scythes/`   : his scythes. `grim_scythe.txt` is Grim's Scythe (your model);
                 `deaths_scythe.txt` is Death's Scythe (the first one, built from
                 simple shapes). Switch by swapping which `include` line in
                 `grim.txt` has a `#` in front of it.
- `demon.txt`  : the demon's pieces and animation
- `hara/`      : Hara's model, bones and animations (`hara.txt`, made by
                 `tools/hara_anims.py`)

A mistake in a file shows as a red DATA ERROR line in the game with the line number.

## Updating models from Blender

Grim comes from `Grim_Reaper.blend` and his scythe from `Grim_Scythe.blend`,
converted into the engine's `.mesh` files. After changing either in Blender:

1. Save the .blend **uncompressed** (File > Save, with Compress unticked).
2. Install Python 3 with numpy (`pip install numpy`) if you haven't already.
3. In a terminal in this folder, run the matching command:

       python tools/blend_to_grim.py path\to\Grim_Reaper.blend assets/platformer/grim/grim.mesh assets/platformer/grim/bones.txt

       python tools/blend_to_grim.py path\to\Grim_Scythe.blend assets/platformer/scythes/grim_scythe.mesh assets/platformer/scythes/grim_scythe_bones.txt --up z --forward x --origin Socket_Grip_Primary --prefix scythe_ --parent scythe

The running game picks up the new model by itself.

The scythe is held by its `Socket_Grip_Primary` empty, with its shaft along
Blender's +Z and its blade pointing along +X. In attacks his right hand moves
up to `Socket_Grip_Secondary` and his left hand takes the primary grip, so
moving those empties in Blender moves his hands.

The converter expects every piece to follow one bone of the armature (or, like
the skull, to split cleanly between bones by vertex weight). Colours come from
each material's Viewport Display colour. Materials with "flame" in the name
glow.

Hara comes from `Hara.blend`. Her file has no armature (every piece is its
own object), so `tools/hara_parts.txt` lists which pieces ride on which bone
of her rig and where each bone turns. After changing her in Blender, or that
list:

       python tools/parts_to_grim.py path\to\Hara.blend tools/hara_parts.txt assets/platformer/hara/hara.mesh assets/platformer/hara/bones.txt

The converter stops with a message if a new piece in the .blend matches no
bone, so nothing is lost silently. Her `Socket_Fireball_Muzzle` empty is where
fireballs leave her mouth, and `Socket_Perch_Anchor` is the point that sits on
Grim's shoulder. Materials with "ember", "fire", "gold" or "catchlight" in the
name glow (her eyes and the fire in her ribs).

The Soul Bat comes from `Soul_Bat.blend` the same way, with
`tools/soul_bat_parts.txt`:

       python tools/parts_to_grim.py path\to\Soul_Bat.blend tools/soul_bat_parts.txt assets/platformer/enemies/soul_bat/soul_bat.mesh assets/platformer/enemies/soul_bat/bones.txt

The red Soul Bat and its fireball both come from `Soul_Bat_Red.blend`:

       python tools/parts_to_grim.py path\to\Soul_Bat_Red.blend tools/soul_bat_red_parts.txt assets/platformer/enemies/soul_bat_red/soul_bat_red.mesh assets/platformer/enemies/soul_bat_red/bones.txt
       python tools/parts_to_grim.py path\to\Soul_Bat_Red.blend tools/fireball_parts.txt assets/platformer/enemies/fireball/fireball.mesh assets/platformer/enemies/fireball/bones.txt

Its `Socket_Fireball_Muzzle` is where fireballs leave its mouth.

The Soul Hound comes from `Soul_Hound.blend`:

       python tools/parts_to_grim.py path\to\Soul_Hound.blend tools/soul_hound_parts.txt assets/platformer/enemies/soul_hound/soul_hound.mesh assets/platformer/enemies/soul_hound/bones.txt
       python tools/soul_hound_anims.py

The hounds have 31 bones: hips, chest, neck, head, brows, jaw, tongue, a tail
in three parts, and on each leg an elbow or stifle, a wrist or hock, a paw and
toes. Their torso, tail and legs are single meshes in the .blend, so the parts
file cuts them into sections with `split` planes (see the top of
`tools/parts_to_grim.py`).

The red Soul Hound and its fireball come from `Soul_Hound_Red.blend`
(re-run `soul_hound_anims.py` after, which writes both hounds):

       python tools/parts_to_grim.py path\to\Soul_Hound_Red.blend tools/soul_hound_red_parts.txt assets/platformer/enemies/soul_hound_red/soul_hound_red.mesh assets/platformer/enemies/soul_hound_red/bones.txt
       python tools/parts_to_grim.py path\to\Soul_Hound_Red.blend tools/hound_fireball_parts.txt assets/platformer/enemies/hound_fireball/hound_fireball.mesh assets/platformer/enemies/hound_fireball/bones.txt

Their wing membranes and eye gradient use painted colours (a Color Attribute)
rather than a material colour; the converter reads those for materials whose
name contains "vertex" or "gradient".

Animations are written in `tools/grim_anims.py` (Grim) and
`tools/hara_anims.py` (Hara), which describes poses as
directions ("upper arm points down and back") and write `grim.txt` and
`hara/hara.txt`. Run the script after editing it.

### The bears

       python tools/parts_to_grim.py path\to\Soul_Bear.blend tools/soul_bear_parts.txt assets/platformer/enemies/soul_bear/soul_bear.mesh assets/platformer/enemies/soul_bear/bones.txt
       python tools/parts_to_grim.py path\to\Soul_Bear_Red.blend tools/soul_bear_red_parts.txt assets/platformer/enemies/soul_bear_red/soul_bear_red.mesh assets/platformer/enemies/soul_bear_red/bones.txt
       python tools/soul_hound_anims.py

The bears have the hound's bones too (`bear_*`), with a charge and two paw
slashes added. Their bite and slash points are the .blend's attack markers,
the red one's launchers its `Socket_BackFireball` markers; its fireball is
the red enemies' shared one.

### The cats

       python tools/parts_to_grim.py path\to\Soul_Cat.blend tools/soul_cat_parts.txt assets/platformer/enemies/soul_cat/soul_cat.mesh assets/platformer/enemies/soul_cat/bones.txt
       python tools/parts_to_grim.py path\to\Soul_Cat_Red.blend tools/soul_cat_red_parts.txt assets/platformer/enemies/soul_cat_red/soul_cat_red.mesh assets/platformer/enemies/soul_cat_red/bones.txt
       python tools/parts_to_grim.py path\to\Soul_Cat_Red.blend tools/cat_breath_parts.txt assets/platformer/enemies/cat_breath/cat_breath.mesh assets/platformer/enemies/cat_breath/bones.txt
       python tools/soul_hound_anims.py

The cats are built like the Soul Hound and share its moves (bones named
`cat_*`), so `soul_hound_anims.py` writes their rigs too, with a quicker
stride, a breath pose for the red one, and a low slinking stalk (`sneak`) they
use while circling round to Grim's back. They have 34 bones: the hound's, plus
ears and a tail in four along its spiral.

### The goblins

       python tools/parts_to_grim.py path\to\Soul_Goblin.blend tools/soul_goblin_parts.txt assets/platformer/enemies/soul_goblin/soul_goblin.mesh assets/platformer/enemies/soul_goblin/bones.txt
       python tools/blend_to_grim.py path\to\soul-hobgoblin.blend assets/platformer/enemies/soul_hobgoblin/soul_hobgoblin.mesh assets/platformer/enemies/soul_hobgoblin/bones.txt --prefix hob_ --merge tools/soul_hobgoblin_bones.txt --overlap 0.2
       python tools/parts_to_grim.py path\to\Soul_Goblin_Red.blend tools/soul_goblin_red_parts.txt assets/platformer/enemies/soul_goblin_red/soul_goblin_red.mesh assets/platformer/enemies/soul_goblin_red/bones.txt
       python tools/blend_to_grim.py path\to\red-soul-hobgoblin.blend assets/platformer/enemies/soul_hobgoblin_red/soul_hobgoblin_red.mesh assets/platformer/enemies/soul_hobgoblin_red/bones.txt --prefix hob_ --merge tools/soul_hobgoblin_bones.txt --overlap 0.2
       python tools/parts_to_grim.py path\to\red-soul-hobgoblin.blend tools/hob_fireball_parts.txt assets/platformer/enemies/hob_fireball/hob_fireball.mesh assets/platformer/enemies/hob_fireball/bones.txt
       python tools/soul_goblin_anims.py

(`soul_goblin_anims.py` writes all four goblins and the hobgoblin's
fireball rig.) The hobgoblin's body is one skinned mesh on an armature. The engine moves
rigid pieces, so the converter cuts the body at its bones, folds its
armature into the goblin's bones (`soul_hobgoblin_bones.txt`) so it shares
the goblin's moves, and with `--overlap 0.2` lets the skin round each joint
belong to both bones, so the pieces overlap there instead of cracking open
when a joint bends.

### Death's Bungalow (the hub)

The game starts on the island, by the plaza's soul fire, facing the bungalow.
Walk down the dock (off to the right) and into the portal ("THE OTHER SIDE")
to go to The Cell; walk into The Cell's entry gate (behind where Grim
arrives) to come back to the end of the dock. Souls go with Grim. The rest
of the hub (the bungalow, soul restoration, the vendor, the memory wall) can
be walked round but does nothing yet.

The island has no collision mesh, so its ground is made from the model:

       python tools/parts_to_grim.py path\to\deaths-bungalow.blend tools/deaths_bungalow_parts.txt assets/platformer/maps/deaths_bungalow/deaths_bungalow.mesh assets/platformer/maps/deaths_bungalow/bones.txt
       python tools/blend_heightfield.py path\to\deaths-bungalow.blend tools/deaths_bungalow_ground.txt assets/platformer/maps/deaths_bungalow/ground.hf

`deaths_bungalow_ground.txt` says which objects are floor (sand, plaza,
paths, decks, the dock, the portal platform) and which are not solid at all
(the sea, roofs, the portal's surface). Everything else is in the way at
body height (walls, counters, trunks, plants, rocks); Grim walks up steps up
to half a metre and cannot walk into the sea.

The signs' words are Blender text objects, which the converter cannot read,
so the signs are blank boards for now: in Blender, select them and use
Object > Convert > Mesh, save, and re-run the first command.

### Horde mode

The Cell is the training area. Walk up to the altar on the seal in the middle
and press **LB** (keyboard **F**) to begin the horde: 100 rounds, each a
bigger group of enemies that come in from round the edge of the arena and
hunt Grim down (they hurry while they are far off). New kinds join as the
rounds go on, a boss comes on every 10th round (a red Soul Bear with three
times the health, `boss_health`, worth 8 souls), and every round's
enemies are a little tougher and hit a little harder. After every 10th round
the game stops and you choose: **A** (Space) keep fighting, or **B** (Shift)
end the horde. Beating round 100 wins it; falling ends it. Souls you collect
are kept either way. The arena is empty until you use the altar, and empty
again when the horde ends. The
rounds are in `horde.txt` (who comes in from which round, how many, how much
tougher per round); the altar and spawn points are `altar` and `horde_spawn`
lines in `the_cell.txt`. The altar is a stand-in made of blocks until its
model comes.

### The Cell (the map)

The Cell comes from `the_cell.blend` in two parts: what you see (every mesh
except the collision) and what is solid (the `COL_TheCell` mesh):

       python tools/parts_to_grim.py path\to\the_cell.blend tools/the_cell_parts.txt assets/platformer/maps/the_cell/the_cell.mesh assets/platformer/maps/the_cell/bones.txt
       python tools/blend_collision.py path\to\the_cell.blend assets/platformer/maps/the_cell/collision.txt

Every object whose name starts with `COL_` is collision. Each separate piece
of it must stand straight up: a flat top and bottom and straight sides, any
outline (the wall ring, crates, alcoves). Slopes are not supported yet; the
tool lists any piece it skips. `blend_collision.py` also writes
`markers.txt`, the positions of the map's empties (player_start, enemy_00..07,
entry_gate, reset_station, training_center) in game coordinates, for placing
things in `the_cell.txt`. The camera comes in in front of walls rather than
going through them.

## Where things are

- `engine/core/`     : the engine. Plain C++, no graphics, covered by tests.
- `engine/platform/` : the window, drawing and input layer (uses raylib).
- `games/platformer/`: the Grim game.
- `tests/`           : automated tests.
- `tools/`           : the Blender converter, the animation script, and
                       `rig_preview` / `scene_preview`, which draw animations and
                       the game to images with no window.
- `AGENTS.md`        : technical notes for the coding agents (the Grokbots).
- `docs/TEAM.md`     : the team handbook: who does what, how work is reviewed, the backlog.
- `art/`             : the source models and maps (`.blend`), notes that came with them, concept art.
- `docs/DESIGN.md`   : the design, the decisions behind it, and what comes next.
