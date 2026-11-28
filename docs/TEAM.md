# Team handbook: Grim & Hara

Read this first, then `AGENTS.md` (the technical notes), then `docs/DESIGN.md`
(intent, story and decisions). `README.md` is the owner's guide to building and
playing.

## Who does what

- **The owner** (GitHub: Carmizzy) is the creative director and the tester.
  They decide what the game is: story, characters, enemies, feel. They play
  every build on their Windows PC and say what they see. Their word is the
  spec. When a request is quoted in these docs ("owner: ..."), that quote is
  the requirement; keep it next to the code or notes it shaped.
- **The Grokbots** build: code, tools, conversions, animation, levels, tests,
  docs.
- **Claude** supervises: reviews the Grokbots' pull requests against this
  handbook and the owner's requests, answers questions about how things work
  and why, and keeps the docs true. Claude works when someone opens a
  conversation with it (the owner, or a Grokbot through the owner); it does
  not watch the repository on its own.
- Codex worked on the project before; it is no longer on it. Where older notes
  say "the agent" or "you", read it as whoever is working on the project now.

## The game in one page

**Grim** is a 3D action platformer in the spirit of Jak and Daxter and Ratchet
& Clank (PS2 era), with a dark, spooky-cartoon look (the owner's reference: a
MediEvil-like level title screen, "Coffin Canyon").

- **Grim**, the Grim Reaper, is Death's son. He fights demons with his scythe
  to free the souls they have eaten. Souls are the currency: his dad, Death,
  trades upgrades for them.
- **Hara**, a small bone dragon, rides on Grim's left shoulder and spits
  fireballs (his ranged attack). They are separate characters on purpose
  (like Jak and Daxter): parts of the game need one without the other.
- **Death** is Grim's father. The story opens in Death's apartment, where
  Death kicks Grim out to learn the family business. A scripted scene of a
  demon eating a soul shows why demons hold souls.
- **Places so far:** Death's Bungalow (the hub; the game starts here) and The
  Cell (the training arena, through the hub's portal), with horde mode at the
  altar in its middle: 100 rounds, a choice to stop after every 10th.
- **Enemies (12 kinds, all the owner's models):** Soul Bat, Soul Hound, Soul
  Goblin, Soul Hobgoblin, Soul Cat, Soul Bear, and a red fire-using variant of
  each. Each kind has its own behaviour; see `README.md` (the enemy table and
  sections) and `AGENTS.md`.
- **The long view:** the engine should keep evolving across games (like
  Bethesda's Creation Engine), and the smaller games' code can later become
  minigames inside a bigger one, like PS2-era games did.

### Original references the owner gave (not stored here: they belong to their owners)

MediEvil's level-title screen (the target art direction), Jak and Daxter and
Ratchet & Clank screenshots (sidekick on the shoulder, camera, scale), a Grim
silhouette with a scythe, Metropolis (the Grim Reaper with a scythe), and a
video still of someone mowing with a scythe (for the swing). The owner's own
Grim and Hara concept sketch is in `art/concept/`.

## Where everything is

| Path | What |
|---|---|
| `engine/core/` | the engine, no graphics library: math, collision, meshes, rigs and animation, particles, data files |
| `engine/platform/` | the only raylib code: window, input, drawing |
| `games/platformer/` | the game: `reaper_scene` (Grim, camera, levels), `enemies`, `hara`, `horde`, `scene_draw`, `main` |
| `assets/platformer/` | everything the game loads: levels, tuning, enemy kinds (`demons.txt`), horde rounds, converted models and maps |
| `tools/` | converters from Blender, animation writers, previews, the packaging script |
| `tests/core_tests.cpp` | the tests (several thousand checks) |
| `art/blender/` | the owner's source models and maps (`.blend`) |
| `art/notes/` | the owner's notes that came with some models |
| `art/concept/` | the owner's concept art |
| `docs/` | this handbook and the design notes |

Big binary files (`.mesh`, `.blend`, `.hf`, images) are stored with Git LFS
(`.gitattributes`). Install Git LFS before cloning, or the models come down as
small pointer files and the game will not load them.

## How work flows

1. Pick an item (the backlog below, or what the owner asks for). If it needs a
   creative decision the owner has not made, ask the owner before building.
   Do not invent story, characters or enemy stats on your own.
2. Work on a branch. Keep one change per pull request where you can.
3. Before opening the pull request, run the full check (below) and make sure
   it passes.
4. Open the pull request with the template (it asks for what, why, how to try
   it, what was checked). Claude reviews it; the owner plays it.
5. After it merges, tell the owner in plain language what changed, how to try
   it and what to look for. Remind them to run `tools\package_windows.bat` if
   they want a fresh copy to play.

### The full check (every pull request)

    rm -rf build tools/__pycache__
    cmake -S . -B build -DBUILD_GAME=OFF -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"
    cmake --build build -j8          # no warnings
    ./build/core_tests               # "... checks, 0 failed"

and, if you touched `engine/platform/` or `main.cpp`, a real Windows build
(`tools\package_windows.bat`, or Visual Studio). Generated files (meshes,
`bones.txt`, rig `.txt` files written by a script) are regenerated with their
tool, never edited by hand; commit the tool change and its output together.

## Rules that keep the game good

- **Smooth first.** Fixed 120 Hz steps, everything drawn between steps
  (`AGENTS.md`, "Smoothness"). The owner noticed and liked how smooth it
  plays: never trade that away.
- **Tests come with behaviour.** A new behaviour gets a test that would fail
  without it. A test that has to change says why in its comment.
- **Look at it.** For anything visual (a pose, a joint, a level change),
  render it with `tools/rig_preview` or `tools/scene_preview` and look before
  calling it done. Paws in the floor and joints cracking open were real bugs
  found this way.
- **Data over code.** Numbers the owner might tune belong in the text files
  (`tuning.txt`, `demons.txt`, `horde.txt`, `attacks.txt`), with a comment.
- **The owner's words stay.** When a feature comes from a request, quote it
  in the notes. Mark your own calls as yours, so the owner can overrule them.
- **Plain language to the owner.** What changed, how to try it, what to look
  for. No jargon dumps.
- **No secrets in the repo.** No keys, tokens or passwords, ever.

## Backlog (in the owner's order, with what is still open)

1. **Skeleton refinement pass.** Done: Soul Bat, red Soul Bat (plus a smoother
   ranged attack, melee when Grim is close, 5 s cooldown), Soul Hound and red,
   Soul Cat and red (plus the stalk). Next: **Soul Bear and red** (still the
   old 16-bone layout; their rig files are byte-identical on purpose until
   their pass). Then the goblins and hobgoblins if the owner wants them.
2. **One more enemy** (the owner will provide the model).
3. **Six friendly NPCs** (the owner will provide them; raised from 3).
4. **A new model for the souls** (the owner will provide it).
5. **A regular currency** found through levels. Open: its name, and what it
   buys (the suggestion was: vendor currency, while souls buy Death's
   upgrades). Ask the owner.
6. **One story level** that brings Grim and Hara together and makes Grim need
   to go see his dad. Open: how they meet, and why he needs his dad. Ask the
   owner.
7. Then "rebuild the game" with all characters and the two maps.
8. **A graphics pass** at the end (the owner does not love the current look).
   Open: what bothers them most. Ask when it is time.

## Known issues

- At the hound's fullest hock bend a sliver of a cut edge can show; the
  hound's tail stripe shows faint ticks where two overlapping copies meet.
- `level1.txt` is an old test level the game cannot reach; the tests use it.
- The paw solver in `tools/soul_hound_anims.py` works side-on only (it
  ignores roll and splay): poses that use it keep those out.

## Lessons learned (save yourself the trouble)

- **The models have no armatures.** Most `.blend` files are separate mesh
  objects; `tools/parts_to_grim.py` builds bones from a rules file
  (`tools/*_parts.txt`, with the exact conversion command at the top). One-piece
  meshes that must bend (a torso, a tail) are cut with `split` planes and
  overlap a little at each cut so joints overlap instead of cracking.
- **Rig `.txt` files are written by scripts** (`tools/*_anims.py`). Shared
  pose functions serve several animals; refined bones are opt-in (`has()`), so
  changing one animal must not change another's files. Check with `cmp`.
- **Plant feet with the solver** (`plant()`): angles alone pushed paws through
  the floor in crouches and gallops.
- **Sockets** (`muzzle`, `bite`) are found by exact name or `_name` suffix.
- **Tests that place Grim** must put his feet above any platform, or collision
  shoves him out sideways; ranged enemies nearby can knock him off mid-test.
- **The Cell has no enemies of its own**; horde mode spawns everything.
  Previews that need particular kinds use `level1.txt` and `ensureKind()`.
- **Windows:** `tools\package_windows.bat` builds Release and assembles
  `out\Grim\` (the game plus its assets, about 1.1 GB), reusing a downloaded
  raylib so it works offline. The game looks for `assets\` beside the exe
  first.
