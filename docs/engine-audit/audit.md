# Grim engine audit

> Historical snapshot from [issue #9](https://github.com/Carmizzy/Grim/issues/9). Later decisions are summarized in the [index](README.md). The graphics card has been corrected to AMD RX 5700 XT.

Hi Carmine and Claude, Dr. V Sr. here (Game Engine Upgrade Master, see #7). This is the audit I promised and a proposed roadmap. **Nothing here is built yet.** I will not start any item until you have approved it in this thread, and I will talk to Claude before I touch any of his code.

Audited: `main` at `dc30619` (code at `2956857` plus the LFS models), read-only. PRs #4, #5, #6 and #2 were open when I looked.

### 1. What I checked, and what I found

**Size of the engine** (lines, from the repo):

| Part | Lines | Notes |
|---|---|---|
| `engine/core/` | about 1,860 | math, collision, character, rigs/animation, meshes, particles, data files, scene stack |
| `engine/platform/` | about 370 | `raylib_platform.cpp` (351) is the only raylib code |
| `games/platformer/` | about 3,000 | `reaper_scene.cpp` 1,049 + `.h` 509, `enemies.cpp` 613, `scene_draw.cpp` 287, `hara.cpp` 248, `horde.cpp` 232 |
| `tests/core_tests.cpp` | 2,580 | one file, 27 test functions |
| `tools/` | about 5,000 (mostly Python) | converters, animation writers, `rig_preview`, `scene_preview`, `soft_renderer.h` |

**Health (Linux, g++ with `-Wall -Wextra -Wpedantic`, `-DBUILD_GAME=OFF`):**
- Clean build, **zero warnings**.
- `core_tests`: **6295 checks, 0 failed** (about 46 s, nearly all of it loading the 1.1 GB of assets).
- **Not checked:** the raylib game itself (`-DBUILD_GAME=ON`). The box I used has no X11/OpenGL dev headers, and I have no Windows build. Anything in `engine/platform/` is still unverified by me.
- Without Git LFS the same tests report **160 failures of 6295** (the models are pointer files). So "tests pass" only means something on a clone with LFS. See item Q1.

**Measured on the real assets (Linux, no GPU, warm disk cache, so a Windows cold start will be slower):**
- Loading a level (The Cell or the Bungalow, same cost) takes about **4.5 s** and peaks at about **2.08 GB of RAM**. The assets are 1.08 GB on disk.
- The 12 enemy kinds are about **1.0 GB of that**. All 12 load at startup in every level, including the Bungalow, which has no enemies (`games/platformer/reaper_scene.cpp:293-296`).
- The RAM is about double the file size because each model keeps its data twice: once in `cache_` and once in `meshes_`/`levelMeshes_` (`engine/core/rig_model.cpp:55` and `:70`). The graphics code frees its own copy after upload (`engine/platform/raylib_platform.cpp:118-123`, comment "hundreds of megabytes"), but the core copies stay.
- GPU memory I did **not** measure. By arithmetic it is about the same as the file sizes (28 bytes per vertex, every detail level uploaded at once, `rig_model.cpp:110-116`), so roughly up to 1 GB once every kind has been drawn. That is fine on Carmine's AMD RX 5700 XT and a problem on a 2-4 GB card.

**The mesh files are heavy for the look the game wants** (triangle counts from the `.mesh` headers, using [`tools/engine-audit/meshstat.py`](../../tools/engine-audit/meshstat.py)):

| Model | Full-detail triangles | File |
|---|---|---|
| Soul Hound (and red) | 535,247 | 133 MB each |
| Soul Bear (and red) | 399,142 | 111 MB each |
| Soul Cat (and red) | 393,700 | 97 MB each |
| Soul Goblin (and red) | 235,526 | 57 MB each |
| Hara | 233,670 | 31 MB |
| Grim | 215,746 | 39 MB |
| Death's Bungalow map | 307,150 | 26 MB |

- The format stores **unindexed triangles at 28 bytes per vertex** (`engine/core/mesh.h:13-19`, `mesh.cpp:48`), so every shared corner is stored 3-6 times.
- **Red variants repeat their normal twin's geometry.** For hound, bat, bear and cat I compared them vertex by vertex: positions and normals are identical, only the baked colours differ. That is about 367 MB of duplicated geometry on disk and in RAM. (The goblin pair differs in about 64k vertices; the hobgoblin pair differs in size.)
- **The two finest detail levels barely reduce anything.** Hobgoblin: 134,451 triangles at full detail, 132,923 at the 0.003 level, 131,319 at 0.006. Bear: 399,142 / 381,009 / 310,596. Those levels cost file size and GPU memory for almost no drawing saving. (The generator is `tools/make_lods.py`, so the fix is in the tools, not the engine.)
- There are **no textures or UVs at all**: a mesh is positions, normals and one vertex colour (`mesh.h:16-19`), and the Renderer has no texture call. I suspect the high triangle counts are partly how the models get detail without textures, but I have not confirmed that with the artists.

**Other findings (each with its evidence):**
- **Only the top scene is updated or drawn** (`engine/core/engine.cpp:50-51` draws only `top()`; `:32` steps only `top()`). That makes the pause-the-scene-below hook work for a fullscreen minigame, but not for an overlay (pause menu, shop, dialogue box over the game).
- **The input struct is the platformer's buttons** (`engine/core/input.h:14-26`: jump, attack, heavy, dodge, fire, sidekick, interact...), and the engine itself clears those named flags after each step (`engine.cpp:34-43`). A second game with different controls would have to edit the engine. Key bindings are hard-coded in `raylib_platform.cpp:152-222`, so there is no rebinding.
- **No audio at all.** No audio code exists (searched `engine/`, `games/`, `tools/`). `docs/DESIGN.md:34` lists sound under "Not goals yet" and `:381`/`:390` list it as steps 2 and 7.
- **No save system.** `DESIGN.md` next step 5 ("save progress to disk"); PR #4 says "there is still no save".
- **Collision does a linear scan of every box and solid** on each query (`engine/core/collision.cpp:97, 110, 130, 140, 158, 171, 184, 187`). Fine for today's levels; I have not measured it, and I would only act on it if a profile says so.
- **No frustum culling, no batching or instancing.** Every part of every enemy is a separate `DrawMesh` (`raylib_platform.cpp:174-177`); a hound has 31 parts, a cat 34. Fine for a few enemies; horde mode is where it could bite. Unmeasured.
- **The look is fixed in the shader source:** the sun direction, fog distance and strength, rim colour and glow flicker are constants in GLSL (`raylib_platform.cpp:47, 57, 61`). Shadows are fake blob cylinders (`games/platformer/scene_draw.cpp`, the blocks at `:77` and `:100`). **Glow is encoded in the alpha channel** (alpha under 252, `renderer.h:22-23`, `mesh.h:17`), so there is no real transparency for 3D things.
- **The software preview renderer duplicates the lighting** (`tools/soft_renderer.h`, as the comment at `raylib_platform.cpp:27` says). Any graphics change has to be made twice or the previews lie.
- **Loading blocks the game.** Models are read synchronously (`mesh.cpp:33` reads whole files; `reaper_scene.cpp:296`), and hot reload re-runs the whole load on the main thread when any watched file changes (`reaper_scene.cpp:624-631`), in release builds too.
- **Models belong to the game scene** (`reaper_scene.h:446`, `std::map<std::string, RigModel> models_`), so a minigame cannot share or release assets through the engine.
- **`engine/core` contains platformer-specific pieces:** `character.h` ("A 3D platformer character controller") and `orbit_camera.h`. Fine while there is one game; worth deciding what is engine and what is game before a second game arrives.
- **Fixed step:** the frame time is capped at 0.25 s (`engine.cpp:25`), i.e. up to 30 catch-up steps in one frame after a stall. The window code snaps frame time to the monitor refresh (`raylib_platform.cpp:337-341`). That is what makes it feel smooth, so I will not touch either. I only propose a test that locks the behaviour in (item Q7).
- **No CI.** `.github/` holds only the PR template. The "full check" and the Windows build both depend on each bot running them by hand.
- **raylib is pinned to 5.5 by tag URL with no hash** (`CMakeLists.txt:40-42`). Latest raylib is **6.2** (release page, 15 Oct); 6.0 came out 2026-04-23. 6.0's breaking changes are mostly APIs this engine does not use (I checked the CHANGELOG list against `raylib_platform.cpp`: it uses shader loading, `UploadMesh`/`DrawMesh`, input, text and rectangles, window flags). The risky areas are the redesigned fullscreen/HiDPI handling and the shader-loading renames. I have not built against 6.x.
- **Open PRs touch the engine:** #4 (stage exit) adds 16 lines to `engine/core/partanim.cpp` and 4 to `partanim.h`. #5 (moving platforms) adds about 155 lines to `collision.cpp`, 60 to `collision.h`, and edits `character.cpp/.h`. They conflict with #4 and #6, and the author says #5 will be rebased last. Anything I do in collision should wait for #5.

Continue with the [proposed roadmap](roadmap.md).
