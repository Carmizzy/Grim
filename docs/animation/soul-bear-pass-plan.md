# Soul Bear / red Soul Bear skeleton refinement — prep plan

## Handoff status — paused

Grim is moving to Codex. This update (31 Dec 2026) records Pete's
[status on issue #1](https://github.com/Carmizzy/Grim/issues/1#issuecomment-7471351476)
from 6 Dec 2026 and takes precedence over the original prep plan below. The
original plan, written by Denny on 28 Nov 2026, is kept as a record of the
initial state.

- **Paused, not canceled.** Carmine moved Pete to another project. No code for
  the bear pass was written, nothing of Claude's was touched, and there was no
  implementation branch.
- **Models available.** The models landed on main in `dc30619`. Both
  `art/blender/Soul_Bear.blend` and `art/blender/Soul_Bear_Red.blend` are
  available through Git LFS for finishing the parts rules. This handoff did not
  rerun the build or tests recorded in the original baseline.
- **Ears decided.** On 28 Nov 2026 the owner said the ears are "Fixed to the
  head" ([decision](https://github.com/Carmizzy/Grim/issues/1#issuecomment-7242305223)).
  The ears get no bones of their own and ride on the head bone.
- **Missing art note.** `art/notes/` still has only
  `Soul_Bear_Red_README.txt` for the bears; the original Soul Bear README is
  still missing.
- **Creative question unanswered.** Issue #1 records no answer on whether
  Carmine wants anything in the new poses beyond a more detailed skeleton for
  the existing charge, slashes, and back fireballs. Do not invent new moves or
  stats.

### Open questions for Claude

Issue #1 has no answer from Claude to either question:

1. May the bear pass extend `tools/soul_hound_anims.py` and `testSoulBears`,
   keeping hound and cat output byte-identical?
2. May the red Soul Bear's `back_l` / `back_r` sockets
   (`bear_back_l` / `bear_back_r`) move from `body` (`bear_body`) to `chest`
   (`bear_chest`)? This reparenting is **Pete's call**, not the owner's. The
   original plan also asks about moving the claw sockets if the claws end up on
   the foreleg toes; that is likewise unconfirmed.

### Plan when resuming

Use the hound-style 31-bone target, keep the existing sockets, keep hounds and
cats byte-identical (checked with `cmp`), add tests, preview with
`rig_preview`, then open a PR with the template and get a check from Hank.

See also the [PR #6 look review](pr6-look-review.md).

---

## Original prep plan (28 Nov 2026)

Denny, 28 Nov 2026, America/Los_Angeles. Read-only prep: no pushes, no PRs, no
committed changes. The pass itself stays blocked until `Soul_Bear.blend` and
`Soul_Bear_Red.blend` land (Git LFS, second commit from Carmine's PC) and
GitHub auth is set up so a branch can be opened. (Update: the models landed in
`dc30619`; see the handoff status above.)

This plan does not invent story, characters, or enemy stats. Health, damage,
ranges, and shot numbers already in `demons.txt` stay as they are (those were
Claude's earlier calls, recorded in `docs/DESIGN.md`).

---

## Baseline (this clone, 28 Nov 2026)

Installed missing build dep: `g++` (Debian 14.2.0). Already present: cmake
3.31.6, python3, numpy 2.5.5.

Full check, as in `docs/TEAM.md`:

    rm -rf build tools/__pycache__
    cmake -S . -B build -DBUILD_GAME=OFF -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"
    cmake --build build -j8
    ./build/core_tests

- Compiler warnings: **0**
- Tests: **6141 checks, 163 failed**

This is a code-and-text-only clone. `art/README.md` says the models
(`assets/**/*.mesh`, `*.hf`), Blender files, and images are added from
Carmine's PC in a second Git LFS commit. `HEAD` has no `.mesh` or `.blend`
files at all (0 in the index). The 163 failures cascade from missing meshes
(`grim.mesh` and the enemy/map meshes the tests load). They are not evidence
of a code regression on this machine. The full check cannot print
`0 failed` until that LFS commit is in (and Git LFS is installed before
pulling it).

Working tree was restored to clean (`git status` clean) after the work below.

---

## Anim-script reproducibility (`cmp`)

Scripts were run in a scratch copy (`/tmp/grim-anims-scratch`), then each
generated rig `.txt` was `cmp`'d against the committed file. The repo tree
was not written to.

| Script | Outputs | Result |
|---|---|---|
| `tools/soul_hound_anims.py` | hound, hound_red, hound_fireball, cat, cat_red, cat_breath, **bear, bear_red** | all **byte-identical** |
| `tools/soul_bat_anims.py` | bat, bat_red, fireball | all **byte-identical** |
| `tools/soul_goblin_anims.py` | goblin, goblin_red, hobgoblin, hobgoblin_red, hob_fireball | all **byte-identical** |
| `tools/hara_anims.py` | `hara/hara.txt` | **byte-identical** |
| `tools/grim_anims.py` | `assets/platformer/grim.txt` | **could not re-run** — needs `assets/platformer/grim/grim.mesh`, which is not in this clone. The committed `grim.txt` was left untouched, so there is no regeneration proof for it yet. |

No generated file that actually re-ran differed from the committed copy.

The two bear rigs (`soul_bear.txt` and `soul_bear_red.txt`) have identical
animation and key lines (1088 lines); only the title comment and `mesh`
name differ. That matches `AGENTS.md`: they are kept byte-identical on
purpose until this pass. After the pass, their *keys* should stay the same
as each other (the red one adds `back_l` / `back_r` sockets in `bones.txt`,
which are not keyed).

During the pass, after any edit to `soul_hound_anims.py`, re-run it and
`cmp` the hound, cat, and projectile outputs against the pre-change copies
(or `git diff --exit-code` on those paths). Bears are allowed to change.

---

## How the hound (16→31) and cat (16→34) passes were done

Both used the same tools. The models have no armatures; `parts_to_grim.py`
builds bones from `tools/*_parts.txt`. Shared poses live in
`tools/soul_hound_anims.py`. New bones are opt-in through `has(bone)`
(looks the name up in that model's `bones.txt` via `use_model`).

**Hound meshed bones (31):** `body` (hips / root), `chest`, `neck`, `head`,
`brow.L/R`, `jaw`, `tongue`, `tail` / `tail2` / `tail3`; each foreleg
`upper` / `lower` (elbow) / `fore_wrist` / `paw` / `fore_toes`; each hind
leg `upper` / `lower` (stifle) / `hind_hock` / `paw` / `hind_toes`. Claws
ride on the toes. Plus a `bite` socket (no mesh). The red hound also has a
`muzzle` socket. `meshes().size() == 31` on both.

**Cat:** the hound's layout plus `ear.L/R` and `tail4` (the tail is a
spiral, cut by three planes) → 34 meshed bones, plus `bite` (and `muzzle`
on the red one).

**Parts rules that made the extra bones:** one-piece meshes (torso, tail,
lower legs, paw pads) are `split` with a plane per new joint and a little
overlap so a bent joint overlaps instead of cracking. Overlaps used on the
hound: torso and tail 3 cm, wrist and hock 5 cm, toes 1.5 cm. `cut` names
the objects that get sliced; `place` puts small pieces (dorsal spines, tail
spikes, the cat's cuffs) whole on the bone whose region holds their centre.
Pivots are either a Blender object (for a named piece) or an `x,y,z` in
Blender space (x left, −y forward, z up).

**Animation:** `legs`, `spine`, `tail`, and `face` no-op or take the old
16-bone path when `has(...)` is false. `run`, `windup`, and `planted`
branch the same way. On the refined skeleton, paws are placed with
`plant()` (side-on FK + a two-joint solver on that model's own rest
lengths, from the parent map). It ignores roll and splay. `plant()` always
writes wrist/hock/toes keys, so it is only called when those bones exist.

**Tests:** `testSoulHound` checks the 31 meshed bones on both hounds, paws
on the ground in the crouch and the red hound's spit stance, and the
gallop's lifted / planted paws. `testSoulCats` checks the 34 meshed bones,
paws planted in the crouch and the breath, two paws down at every moment of
the stalk, and ears flattening.

---

## The bears' current state (old 16-bone layout)

**16 body bones** (both): `bear_body`, `bear_head`, `bear_jaw`, `bear_tail`,
and each leg `fore/hind` + `upper/lower/paw` + `.L/.R`. No chest, neck,
brows, tongue, tail segments, wrists, hocks, or toes.

**Sockets:**

- Both: `bear_bite` (parent `bear_jaw`, marker `Attack_Bite_Mouth`),
  `bear_claw_l` / `bear_claw_r` (parent `bear_fore_paw.L/R`, markers
  `Attack_Slash_Paw.L/R`).
- Red only: `bear_back_l` / `bear_back_r` (parent `bear_body`, markers
  `Socket_BackFireball.L/R`).

`bones.txt` is generated from `733616b0-Soul_Bear.blend` /
`781fdb85-Soul_Bear_Red.blend` + the parts files. The `.blend` files are
not in the repo yet. There is no separate "rig .txt" besides
`soul_bear.txt` / `soul_bear_red.txt` (written by `soul_hound_anims.py`).

**Clips (both, same keys):** `idle` 2.0 loop, `run` 0.55 loop, `windup` 0.5
once, `lunge` 0.44 loop (the charge; `charge()` = `run()` then a
head-down, jaw-open overwrite), `slash_l` / `slash_r` 0.75 once, `hurt`
0.3 once. No `sneak`, no `aim` / `spit` (the red bear is written with
`red=False`; its fireballs leave the back during the charge, not the mouth).

**`demons.txt` (do not change in this pass):** both are swoop ground kinds,
health 20, bite 12, size 3.2, middle 0.85, hop 0.05, windup 0.6, lunge
speed 9 / time 0.9, range 6.5, recover 1.2, bite 0.6, slash range 2.6 /
damage 9 / windup 0.45 / time 0.3. The red one adds `charge_shots=2`,
`charge_shot_at=0.33`, `charge_shot_spread=1.3`, `charge_shot_damage=8`,
and uses `hound_fireball`.

**`testSoulBears` today:** both have the clips and bite/claw sockets; the
red one has the back sockets and `chargeShots == 2`; up close it slashes
left then right for `slashDamage`; from `range` it charges and bites; the
red one fires exactly two shots from high on its back, one each side of
Grim, and no more. It does not yet check a refined bone list or planted
paws.

**Art notes:** `art/notes/Soul_Bear_Red_README.txt` only. It points at an
"original README" for the regular Soul Bear (bite/claw markers, jaw hinge),
which is not in `art/notes/`. Useful facts already in the red note:

- Unrigged; 157 source mesh objects; jaw, tongue and lining follow
  `Head_LowerJaw` (local X +15° opens farther).
- `Forepaw_Assembly.L/R` moves each forepaw and its claws.
- `Socket_BackFireball.L/R` sit on opposite sides of the dorsal spine, just
  above the shoulder hump. Local +Z is the firing direction (forward, up,
  slightly out). "Attach them to the upper-spine/torso bone when adding the
  final skeleton."
- Charge-preview timing (30 fps, frames 1–60): charge starts at frame 8;
  both fireballs leave together at frame 18 (`charge_shot_at=0.33` is
  already in data). This is a blocking preview, not a finished run cycle.

---

## Proposed target bone list

**Denny's call:** give both bears the hound's 31 meshed bones (prefix
`bear_`), and keep the existing sockets.

Meshed (31):

- `bear_body` (hips / root, still at 0, 0.85, 0 in model space unless the
  mesh says otherwise)
- `bear_chest` (parent body)
- `bear_neck` (parent chest)
- `bear_head` (parent neck)
- `bear_brow.L`, `bear_brow.R` (parent head) — `Head_AngryBrow.?` are
  already separate pieces on `head`
- `bear_jaw` (parent head)
- `bear_tongue` (parent jaw) — `Mouth_Tongue` is already a separate piece,
  currently on `jaw`
- `bear_tail`, `bear_tail2`, `bear_tail3` (a tail in three, like the hound)
- Each foreleg: `fore_upper`, `fore_lower`, `fore_wrist`, `fore_paw`,
  `fore_toes`
- Each hind leg: `hind_upper`, `hind_lower`, `hind_hock`, `hind_paw`,
  `hind_toes`

Sockets (no mesh), names unchanged so game code keeps working:

- `bear_bite` — still parent `bear_jaw`
- `bear_claw_l` / `bear_claw_r` — see open question below; today they
  parent `fore_paw`, but on the hound the claws ride on the toes
- Red only: `bear_back_l` / `bear_back_r` — **Denny's call:** reparent from
  `bear_body` to `bear_chest`, following the owner's "upper-spine/torso
  bone" note, so they follow the back as it flexes in the charge

**Not in the default list:**

- `ear.L/R`: `Ear_*` are already separate pieces on `head`. Cats got ear
  bones because the ears are a big part of the pose (flatten on crouch and
  stalk). Resolved: the owner said "Fixed to the head", so bear ears get no
  bones and stay on the head bone.
- `tail4`: the cat needed a fourth section because its tail is a spiral. A
  shorter bear tail should stay at three, like the hound, unless the mesh
  is long enough to need a fourth cut (pending the mesh).

Expected `meshes().size()`: 31 on both, plus the sockets above in the rig
(3 on the regular bear, 5 on the red one).

---

## Parts-rule changes (once the `.blend` is available)

Edit `tools/soul_bear_parts.txt` and `tools/soul_bear_red_parts.txt` the
same way, then re-run the commands already at the top of those files (and
in `README.md`). The red file keeps `skip Fireball_*` and the two back
sockets. `parts_to_grim.py` itself should not need a code change; it
already has `split` / `cut` / `place`.

Planned rule work:

1. Split `Body_HeavyBearTorsoAndNeck` (and the lava/spine pieces that ride
   with it) into `body` / `chest` / `neck`, with `place` for
   `Spine_Dorsal*`, `Lava_Hump*`, `Lava_RibFork*` and similar, once their
   centres are known.
2. Split `Tail_*` into three sections.
3. Split each lower-leg mesh (`Foreleg_HeavyForearm.*` / `Forearm_*.*`,
   `Hindleg_ShortShinAndHeel.*`) at the wrist or hock. The hind name
   already includes the heel, so the hock plane has to come from the mesh.
4. Split each paw (`Forepaw_*.*`, `Hindpaw_*.*`) into pad (`paw`) and
   claws (`toes`), if they are one piece like the hound's pad; or parent
   already-separate claw objects to `toes`.
5. Move `Head_AngryBrow.L/R` onto `brow.L/R`, and `Mouth_Tongue` onto
   `tongue`.
6. Recompute every new pivot from where the pieces actually meet in the
   `.blend` (Blender x,y,z). Do not reuse the hound's numbers; the bear is
   heavier, with "Massive" forearms and a "ShortShinAndHeel".
7. Reparent the back sockets to `chest` (red file). Decide claw-socket
   parents after seeing whether the claws sit on the new `toes` bones.

**Cannot be decided without the mesh:** exact plane points and normals;
overlap widths (start from the hound's 3 / 5 / 1.5 cm and tweak if a joint
cracks or a sliver shows); which lava / forearm / cuff-like objects are
`cut` vs `place`; whether the paw is one mesh or an assembly with separate
claws (`Forepaw_Assembly` in the red README vs `Forepaw_*.L` in the parts
file); tail length and therefore 3 vs 4 sections;
exact socket offsets if the markers move when reparented.

---

## Animation script changes (`soul_hound_anims.py`)

This file is Claude's. Carmine's rule: do not change Claude's code without
talking to Claude first. Ask in a GitHub note before editing. The changes
below are meant to keep every non-bear output byte-identical via `has()`
(and by only touching `charge()` / `slash()`, which run when `bear=True`).

Once the new bones are in `bones.txt`, `has('chest')`, `has('fore_wrist.L')`,
`has('tail2')`, `has('brow.L')`, and `has('tongue')` all become true for
the bears. Shared functions then take the refined path automatically:

- `idle`, `hurt`: spine, face, multi-part tail, refined `legs()`
- `run`: the planted-paw gallop (and therefore the charge, which starts
  from `run`)
- `windup`: the planted crouch instead of the old angle-only one

**Bear-only edits (safe for `cmp` on hounds/cats):**

- `charge()` today overwrites `head` with a simple-skeleton absolute
  pitch after `run()`. On a refined spine that would leave the chest and
  neck out of the head-down charge. Re-pose it with `spine()` so the
  chest/neck/head add up to a head-down, jaw-open charge, without changing
  `run()` itself.
- `slash()` today starts from `idle(0)` and writes only `fore_upper` /
  `fore_lower` / `fore_paw` on the slashing side, and `head` directly. Once
  wrists and toes exist: fold the wrist and splay/curl the toes on the
  swinging paw; use `spine()` for the rear/roar; `plant()` the other three
  paws so they stay on the ground while it rears (the body lifts
  `dy=0.08`).
- If the shared gallop path looks wrong on the bear's shorter, heavier
  legs in preview (paws short of the ground, or a gait that is too light),
  add bear-only reach / mid / toes numbers in `run` / `windup` / `charge`,
  gated so hounds and cats do not change. Do **not** change `plant()`
  defaults globally — that would break hound/cat `cmp`.

`write_hound(..., red=False, bear=True, stride=0.55)` stays as it is: no
aim/spit clips, looping `lunge` is still the charge, slashes stay.

---

## Tests to add (`testSoulBears`)

Mirror `testSoulHound` / the skeleton block of `testSoulCats`. Keep the
existing slash / charge / two-fireball behaviour checks; if a check has to
change, say why in a comment. Do not invent new combat numbers.

- Both models: `meshes().size() == 31` (or whatever the final count is if
  ears / `tail4` are added).
- These bones exist and have a mesh: `bear_chest`, `bear_neck`,
  `bear_brow.L`, `bear_tongue`, `bear_tail2`, `bear_tail3`,
  `bear_fore_wrist.L`, `bear_fore_toes.R`, `bear_hind_hock.R`,
  `bear_hind_toes.L` (same style of sample list as the hound test).
- Sockets still present: `bear_bite`, `bear_claw_l`, `bear_claw_r`; red
  also `bear_back_l`, `bear_back_r`.
- Paws on the ground in `windup`, and in `run` / `lunge` (the charge):
  lifted clear on the swing, flat and not through the floor when down,
  same kind of bounds as `testSoulHound`.
- Slash: the slashing claw socket travels a clear arc; the other three
  paws stay near ground height while it rears.
- Red: back sockets stay high during the charge (existing shot-height
  check should still pass after reparenting to `chest`).

---

## Preview commands (once meshes exist)

Look before calling it done (`docs/TEAM.md`). `rig_preview` and
`scene_preview` need the `.mesh` files, so these wait on the LFS commit.

Clips, several times each, both bears (the red one is the same keys plus
back sockets):

    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt idle /tmp/bear_idle.ppm 35 20 0 0.5 1.0 1.5
    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt run /tmp/bear_run.ppm 35 20 0 0.14 0.27 0.41
    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt windup /tmp/bear_windup.ppm 35 20 0.5
    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt lunge /tmp/bear_lunge.ppm 35 20 0 0.11 0.22 0.33
    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt slash_l /tmp/bear_slash_l.ppm 35 20 0 0.3 0.55 0.75
    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt slash_r /tmp/bear_slash_r.ppm 35 20 0 0.3 0.55 0.75
    ./build/rig_preview assets/platformer/enemies/soul_bear/soul_bear.txt hurt /tmp/bear_hurt.ppm 35 20 0 0.12

`PREVIEW_DIST` and `PREVIEW_FOCUS=bear_fore_paw.L` (or a claw / back
socket) for close looks at planted paws, a bent wrist, a cut joint, and
the back launchers.

In-game (needs `SCENE_LEVEL=level1.txt` if the default level has no
room; `ensureKind` is already wired):

    SCENE_LEVEL=level1.txt ./build/scene_preview assets/platformer bears /tmp/bears_

That scenario places a red Soul Bear in front of Grim and records the
circle, rear, charge, and the two back fireballs. There is no dedicated
slash scenario; use `rig_preview` on `slash_l` / `slash_r`, and if needed
a short `scene_preview` look with a bear placed inside `slash_range`
(about 2.6 m). Check both colour variants in `rig_preview`. Look for:
paws through the floor, joints cracking, a slash that misses the claws, a
charge that does not flex the back, fireballs leaving the wrong place or
clipping the skull/spines.

Also `cmp` the hound and cat generated files after the script re-run.

---

## Original open questions and blockers (28 Nov 2026)

Superseded by the handoff status at the top of this document.

### Blockers (work cannot start without these)

1. **The bear `.blend` files are not in the repo** (`Soul_Bear.blend`,
   `Soul_Bear_Red.blend`, via Git LFS). Cut planes, pivots, and several
   bone-list decisions cannot be finished without them.
2. **The second LFS commit with all `.mesh` / `.blend` / image files has
   not landed**, so this clone cannot pass `core_tests` (`163 failed`) or
   render previews. Git LFS is also not installed on this machine yet.
3. **GitHub auth is not set up here**, so no branch / PR until that is
   connected.
4. **The original Soul Bear README is missing** from `art/notes/` (the red
   README says "see original README" for bite/claw markers and jaw setup).
   Please add it with the blends if it exists.

### For Carmine (creative)

5. Should the bear's ears get their own bones and move (for example flatten
   back in the windup roar and the slash), or stay locked to the head?
   **Resolved:** owner: "Fixed to the head".
6. Anything he wants to see in the new poses beyond a more detailed
   skeleton for the existing charge, slashes, and back fireballs? I will
   not invent new moves or stats.

### For Claude (code Claude wrote — ask before editing)

7. Permission to extend `tools/soul_hound_anims.py` as above (`charge()` /
   `slash()` for the refined spine, wrists, toes, and planted supporting
   paws; bear-only gait tweaks if preview needs them; no global `plant()`
   default changes), and to extend `testSoulBears` with the skeleton / paw
   checks, keeping hound and cat outputs byte-identical via `has()` and
   `cmp`.
8. **Denny's call, please confirm:** reparent `bear_back_l` / `bear_back_r`
   to `bear_chest`. And, if the claws end up on `fore_toes`, move
   `bear_claw_l` / `bear_claw_r` to those bones so the slash volume follows
   the claws. Game code finds sockets by exact name or `_name` suffix, so
   the names themselves would stay.

---

## When the files land — order of work

1. Note to Claude (GitHub) with the script/test ask above; wait for a go.
2. Branch, one change.
3. Inspect both `.blend`s (object names, tail shape, paw/claw split, ear
   size, marker positions and back-socket axes). Finish the parts rules.
4. Convert both bears; inspect `bones.txt`.
5. Script updates; regenerate; `cmp` hounds, cats, and projectiles against
   the pre-change files.
6. Tests and previews; fix until paws and joints look right.
7. Full check (0 warnings, `... checks, 0 failed`).
8. PR with the template.
