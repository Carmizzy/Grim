# Hub island: level-design notes

Rusty's design work for Death's Bungalow, the Hub (`assets/platformer/deaths_bungalow.txt`).
Nothing in this folder is loaded by the game. The live map, spawn and collision
are unchanged.

**Option B, the long pier, is Carmine's chosen direction.** It is not built yet.
The spec is still unfinished: there is no `B_spec.md`.

The dock spawn (Grim starting on the portal dock) is a separate change, paused
in [PR #10](https://github.com/Carmizzy/Grim/pull/10). The layout sketches
assume that spawn (`21.5 1.9 19.3`, facing 229).

## Chosen layout: Option B

Carmine picked Option B so the Hub feels bigger. Summary from the sketches:

- Land about 76 x 57 m, about 2,580 m^2 walkable (today about 1,457 m^2).
- A 24 m pier from the dock to the island.
- The bungalow and plaza block moves 10 m west and 14.5 m north, putting the
  plaza at (-10, -11.5) and the rest deck at (-12, -19.5).
- Spawn to bungalow is 52 m, about 5.7 s at `run_speed` 9.

The dock, portal and planned spawn stay where they are. Buildings keep today's
size; they are only moved, never rotated or scaled.

## `layout/`

Sketches and numbers for a larger island. Design only.

| File | What |
|---|---|
| `layout_B.png` | Option B, the chosen plan |
| `README.md` | Rusty's comparison of today and options A, B and C |
| `B/B_numbers.json` | Option B measurements |
| `B/make_B.py` | writes those Option B numbers (needs `make_layouts.py` and the height-map dumps it was written against) |
| `layout_A.png`, `layout_C.png`, `layout_compare_ABC.png` | the alternatives, and all three side by side |
| `summary_ABC.json`, `make_layouts.py`, `run_log.txt` | the generator, its numbers, and the printed log |

`make_layouts.py` and `make_B.py` still point at the original scratch paths
(`/workspace/rusty/island/...`). They are kept as the record of how the
sketches were made.

## Renders of the current Hub

These show the island as it is in the game today, not Option B.

- Overviews: `overview_top.png`, `overview_north_looking_south.png`,
  `overview_south_looking_north.png`, `overview_east_looking_west.png`,
  `mid_west_wide.png`
- Walkable map: `hub_walkable_map.png` (beige walkable, red blocked)
- Player views: `player_spawn_default.png`, `player_spawn_toward_dock.png`,
  `player_west_plaza.png`, `player_near_dock.png`

Dock-spawn pictures, for [PR #10](https://github.com/Carmizzy/Grim/pull/10):

- `hub_layout_dock_spawn.png`
- `dock_spawn_view_facing_island.png`
- `dock_spawn_view_high.png`

## Waypoints and helper tools

`wp_*.txt` are paths from today's plaza spawn. `dock_wp_*.txt` are the same
kind of path from the planned dock spawn. Each line is an `x z` point, used
by a wander / reachability check.

`island_view.cpp` renders the Hub from chosen cameras and times runs along
those waypoints. `wander.cpp` walks Grim from the dock spawn and checks he
stays on the floor. Both are standalone scratch tools. CMake lists sources
by name, so they are not part of the build.
