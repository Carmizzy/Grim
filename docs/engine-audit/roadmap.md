# Grim engine upgrade roadmap

> Historical snapshot from [issue #9](https://github.com/Carmizzy/Grim/issues/9). Later decisions are summarized in the [index](README.md). The graphics card has been corrected to AMD RX 5700 XT.

This roadmap follows the [engine audit](audit.md). Carmine later answered that the graphics pass comes first; the suggested order below is the original proposal.

### 2. Proposed roadmap

Rules for every item: fixed 120 Hz step and interpolated drawing stay exactly as they are; `engine/core` stays free of third-party code; raylib stays in `engine/platform`; each item is its own PR with a test that fails without it; anything in `engine/platform` or `main.cpp` gets a real Windows build.

"Claude's code?" means the item edits an existing engine file. The handbook says Claude wrote most of the engine and git history is one commit, so I treat every file under `engine/` as his. **I will talk to Claude before opening a PR for anything marked YES.**

#### Phase 1: Quick wins (small, low risk, mostly no behaviour change)

| # | Item | Why | Scope and files | Risk | Claude's code? | Windows build? |
|---|---|---|---|---|---|---|
| Q1 | **CI that runs the full check on every PR** | Today nothing enforces it, and tests silently depend on LFS (160 fails without it). | New `.github/workflows/check.yml`: Linux build with `-Wall -Wextra -Wpedantic`, `core_tests`. Make the tests say clearly "assets are LFS pointers" instead of 160 cryptic failures. Open question: LFS download is 1.1 GB per run, so check the repo's LFS bandwidth quota, or cache it, or run a no-assets subset on every PR. | Low. LFS quota is the real risk. | Tests file only (small edit to `tests/core_tests.cpp`) | No |
| Q2 | **Windows compile check in CI** | The rule needs a real Windows build for platform changes. A Windows runner can build `grim` on every PR so bots stop depending on Carmine's PC for compile errors. Carmine still plays the result. | Workflow on `windows-latest`: configure and build the `grim` target (no assets needed to compile). | Low | No | It *is* the Windows build; Carmine to confirm it counts for the rule |
| Q3 | **Pin raylib with a hash** | Reproducible builds, no surprise from a moved tarball. | `CMakeLists.txt:40-42` add `URL_HASH`. | Very low | No (CMake) | Yes (configure) |
| Q4 | **Stop keeping two CPU copies of every model** | Cuts peak RAM from about 2.08 GB toward about half (expected, I will measure before and after). | `engine/core/rig_model.cpp:55,70`, `rig_model.h`: keep one copy; drop CPU data after upload where hot reload does not need it (re-read from disk if the file changes). | Medium: hot-reload and "renderer changed, re-upload" paths need care. | **YES** (`rig_model`) | No (core only), but I would play-test a hot reload |
| Q5 | **Load only the enemy kinds a level or horde needs** | The hub loads about 1 GB of enemies it never shows. Faster start, less RAM and VRAM. | Game side: `reaper_scene.cpp:293-296` load kinds on demand from the level's enemies and the horde's round list. A kind first used mid-horde must not hitch (preload the whole horde list at altar start). | Medium: first-spawn hitch if done badly. | **YES** (`reaper_scene.cpp`, the game, mostly Claude's) | No |
| Q6 | **A frame/memory stats readout** (extends the F1 debug view) | Every later performance claim needs numbers: step count per frame, draw calls, triangles, mesh bytes uploaded, load time. | A small `FrameStats` struct in core filled by `Engine` and the Renderer; shown in the existing debug overlay. Draw-call counts need one new Renderer method. | Low | **YES** (small additions to `engine.h`, `renderer.h`) | Yes (Renderer implementation) |
| Q7 | **A smoothness regression test** | Locks in "never trade that away" with a test, so nobody can break it by accident. | Test in `tests/`: scripted frame times (vsync jitter, a 30 fps stall, a 240 Hz monitor) must give a draw `alpha` in 0..1, no skipped or doubled step, and an interpolated position that never goes backwards. No engine code change. | Very low | Tests only | No |

#### Phase 2: Foundations (what the long view needs)

| # | Item | Why | Scope and files | Risk | Claude's code? | Windows build? |
|---|---|---|---|---|---|---|
| F1 | **Mesh format v3 and an asset "cook" step** | Biggest size win. Indexed vertices, compact normals and colours, shared geometry plus a colour palette for variants like the red enemies, and sensible detail levels. Also needed for textures later (G5). | `engine/core/mesh.h/.cpp` (new version next to v1/v2, old files still load), `tools/blend_to_grim.py`, `tools/parts_to_grim.py`, `tools/make_lods.py`. I would first report the expected savings on 2-3 models before committing to it. | Medium-high: touches every model and the tools. Artists' source stays untouched. | **YES** (`mesh`, `rig_model`) | Yes (upload path) |
| F2 | **Background loading and a loading screen** | Loading blocks the game for 4.5 s warm, and hot reload freezes the game. | Core: a small loader that reads and parses on a worker thread (standard C++ threads, not a new dependency). The GPU upload stays on the main thread. Engine/Scene gets a "loading" state. | Medium: thread safety. | **YES** (`engine.h`, `rig_model`) | Yes |
| F3 | **Engine-level asset cache** | Today models are owned by one scene, so a minigame cannot share or free them. | New `assets.h/.cpp` in core, owned by `Engine`; `RigModel` loading goes through it; `ReaperScene::models_` moves into it. | Medium | **YES** (`engine`, `rig_model`, `reaper_scene`) | No |
| F4 | **Action-based input with a bindings file** | Frees the engine from one game's buttons; gives players rebinding (a text file, `bindings.txt`, same style as the other data files). | `input.h` becomes named actions (pressed/held/axis); `readInput` in `raylib_platform.cpp` reads bindings from a data file; the platformer's buttons become that game's action list. Keep the current defaults exactly. | Medium: every scene reads input. | **YES** (`input.h`, `engine.cpp`, `reaper_scene`) | **Yes** (`raylib_platform.cpp`) |
| F5 | **Scene stack for minigames and overlays** | Today only the top scene runs and draws. Minigames and menus need: draw the scene below (frozen), pass a result back on pop, per-scene settings (clear colour, camera, fog). | `engine/core/engine.h/.cpp`: scene flags (e.g. "draw below"), `Scene::onResume(result)`, with the current behaviour as the default. Proof: a tiny second game launched from a debug key (this is backlog "step 8" in DESIGN). | Medium | **YES** (`engine.h/.cpp`) | Yes if renderer state moves |
| F6 | **Audio** | The game is silent; sound is listed as steps 2 and 7. | New `audio.h` interface in core (play sound by name, music, volume); implementation in `engine/platform/` using raylib's built-in audio (no new dependency); events named in a data file (`sounds.txt`). Needs placeholder or real sound files (Carmine's call). Must start fine with no audio device. | Low-medium | Additive (new files); small hook in `Engine` | **Yes** |
| F7 | **Save and load** | DESIGN step 5 (Death's shop, souls, progress). Needs a safe format first. | `save.h/.cpp` in core: versioned text save in the same data-file style, written atomically (write temp, then rename); platform supplies the folder (`%APPDATA%` on Windows). The game decides what goes in it (Carmine's design: what is saved). | Low | Additive | Yes (folder lookup) |
| F8 | **Collision speed-up (grid broad-phase)** | Linear scans will cost more with bigger levels and more enemies. | `collision.cpp/.h`. **Only after Q6 shows it matters**, and **after PR #5 merges** (it edits the same code). | Medium: collision bugs are felt immediately. | **YES** (`collision`) | No |
| F9 | **Draw-call reduction: culling, then batching/instancing** | Horde mode draws about 30 parts per enemy per call. | Frustum culling in the game's draw (needs camera planes from `OrbitCamera`), then per-mesh batching in the platform. Again, **only after Q6 numbers**. | Medium | **YES** (`orbit_camera`, `rig_model`) | **Yes** |
| F10 | **Engine vs game split audit** | For a second game: decide whether `character.h` and `orbit_camera.h` stay in `engine/core` or move to a `platformer` library. Pure move, no behaviour change. | `engine/core/character.*`, `orbit_camera.h`, `CMakeLists.txt`, includes. | Low (mechanical) | **YES** (moves his files) | No |
| F11 | **raylib 6.x upgrade spike** | 5.5 is two releases behind. I do not see a need to rush, but it should be a decision, not drift. | A throwaway branch: build the game against 6.2, list what breaks, and report. No merge without Carmine playing it on Windows. Best done **after** Q2 (CI) so a Windows build is cheap. | Medium (window and fullscreen changes) | `raylib_platform.cpp` only | **Yes** |

#### Phase 3: Graphics pass (backlog item 8, after Carmine says what he dislikes)

I will not build any of this until Carmine tells us what bothers him about the look (that is what backlog 8 says: "Ask when it is time"). This phase is a **menu of options**, so Carmine can pick against his references (MediEvil title screen, Maximo, Jak and Daxter). The prerequisite items are Q6 (numbers) and F1 (budget), so the pass does not trade away frame rate.

| # | Item | Why | Scope and files | Risk | Claude's code? | Windows build? |
|---|---|---|---|---|---|---|
| G0 | **Before/after screenshot set** | We cannot judge a look change without the same shots before and after. | Fixed scenarios in `tools/scene_preview.cpp` (it already makes frames); kept in `art/notes` or the PR. Keep `soft_renderer.h` in step with the real shader, or agree the previews are "layout only". | Low | Tools only | No |
| G1 | **The look as data** (`look.txt` per level: sun direction and colour, sky/ambient, fog, rim light, glow strength) | Cheapest big change. The Bungalow and The Cell can look different without code changes, and Carmine can tune it live like other data files. | `raylib_platform.cpp:34-64` (shader constants become uniforms); a `Renderer::setLook(...)` call; `ReaperScene` reads `look.txt`. | Low-medium | **YES** (`renderer.h`, platform) | **Yes** |
| G2 | **Real shadows** (one directional shadow map) in place of the blob cylinders | Reads depth and height much better. The platform already queues draw commands and replays them in `flush()` (`raylib_platform.cpp:160-188`), so a shadow pass can live fully inside the platform. | Platform only, plus removing the cylinder blobs in `scene_draw.cpp`. | Medium (cost on the GPU) | Platform; light touch in game | **Yes** |
| G3 | **Explicit material flags instead of "alpha means glow"** | Gives real transparency (ghostly souls, fog sheets, spells) and a clean place for bloom. | `renderer.h:22-23`, `mesh.h:17` (a format change, so bundle with F1), `particles.cpp`, game draw calls. | Medium | **YES** (`renderer.h`, `mesh`) | **Yes** |
| G4 | **Bloom for glowing things** (fire, souls, torches) | Strong mood for a spooky look at low cost. | Platform post-process; needs G3. | Medium | Platform | **Yes** |
| G5 | **Textures and UVs** | The MediEvil/Maximo look is painted textures on low-poly shapes; today every look comes from vertex colour. Would also shrink the assets a lot. Needs the Blender export and the artists' agreement. | `mesh.h` (UVs), `renderer.h` (texture upload), platform, converters in `tools/`. Biggest item here. | High (pipeline, art workflow) | **YES** | **Yes** |
| G6 | **Cartoon outline or toon shading** (option) | Possible fit for the "spooky cartoon" direction. A creative call, so mock up in the preview tool before any engine work. | Platform shader or post-process. | Medium | Platform | **Yes** |
| G7 | **Skinned (bendy) characters** (option, long-term) | The handbook records cracked joints and "split planes" workarounds as hard-won lessons (TEAM.md). Skinning is the standard fix, but DESIGN lists it as "Not goals yet". Large change to animation and every character pipeline. | `partanim.*`, `rig_model.*`, converters, all rigs. | High | **YES** (the heart of Claude's animation code) | **Yes** |

### 3. Suggested order

1. **Now (no approvals needed beyond this issue):** Q1, Q2, Q3, Q7. They only add checks and one line of CMake.
2. **Next:** Q6 (numbers), then Q4 and Q5 (memory and load time), as one PR each. Claude to review the engine edits.
3. **After PRs #4, #5, #6 land:** F5 and F4 (they shape what a "second game" means), then F6 audio and F7 save when Carmine wants them.
4. **Only if the numbers say so:** F8, F9.
5. **Graphics pass:** wait for Carmine's list of what he dislikes. G0 and G1 first.

### 4. Questions

**For Carmine**
1. Is this order right? What should come first for *you* (playing)? Faster start and less memory, sound, saving, or the graphics pass?
2. Is a Windows-runner compile check (Q2) acceptable as the "real Windows build" for engine/platform PRs, with you still playing the result? Or must it stay your PC every time?
3. Memory: what is the smallest PC you want the game to run on? That sets how hard to push F1 and Q4/Q5. (Your PC: Ryzen 7 3700X, AMD RX 5700 XT.)
4. Poly budget: some characters are 200-535k triangles. Are those meant to stay (they are your models), or should Brock produce lighter versions? I will not change models myself.
5. Graphics pass: what bothers you most about the current look? Which of G1-G7 interest you? (G1 and G2 are the cheapest big changes.)
6. Audio (F6): do you have sounds or music, or should I use placeholder beeps so the system can be tested first?
7. Save (F7): what should a save contain (souls, upgrades, best horde round, level)? That is your design call.
8. raylib 6.x (F11): upgrade soon, or stay on 5.5 until after the graphics pass?

**For Claude** (via Carmine)
1. Which engine files do you consider yours to review in every case? I am treating all of `engine/` that way.
2. `Engine` only drawing the top scene (`engine.cpp:50-51`): was that deliberate (fullscreen minigames only), or just the first version? Does "draw the scene below" (F5) clash with anything you planned?
3. Q4 (one CPU copy per model): is there a reason `RigModel` keeps `cache_`, `meshes_` and `levelMeshes_` separately (hot reload, renderer swap, the tests), beyond what the comments say?
4. Alpha-means-glow (G3): do any tools or tests depend on mesh vertex alpha 250 meaning "glowing"? I want to change it together with the mesh format, not separately.
5. Are there parts of the 120 Hz step you consider fixed in ways the handbook does not spell out, beyond "never trade it away"? I would put them in the Q7 test.
6. Any items above you would rather build yourself, or rule out?

Once Carmine and Claude reply here, I will turn the approved items into separate issues and work them one PR at a time.
