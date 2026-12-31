# Larger Death's Bungalow island: layout sketches (design only; no repo files changed)

Files: layout_A.png, layout_B.png, layout_C.png, layout_compare_ABC.png, make_layouts.py (script), summary_ABC.json (numbers).
Dock, portal and spawn never move (portal 23 1.2 22.1, spawn/arrive 21.5 1.9 19.3 facing 229). Buildings keep today's size
(their floor/blocked cells are copied from today's ground.hf, only moved, never rotated or scaled).
Walkable m2 is an estimate: real blocked cells inside the moved areas, plus today's scenery density (24% blocked) on the new open land.
Times = path length / 9 m/s (the real engine runs came in about 3% slower from turning).

| | Today | A Wider yard | B Long pier, grand axis | C Bay |
|---|---|---|---|---|
| Land footprint | 53x46 | 72x56 | 76x57 | 82x62 |
| Walkable m2 | 1,457 | ~2,530 (+73%) | ~2,580 (+77%) | ~2,840 (+95%) |
| Pier | ~14 m | 13 m | 24 m | 10 m |
| Spawn -> bungalow deck | 34 m, 3.8 s | 34 m, 3.8 s | 52 m, 5.7 s | 63 m, 7.0 s |
| Spawn -> vendor | 27 m, 3.0 s | 39 m, 4.4 s | 47 m, 5.2 s | 41 m, 4.6 s |
| Spawn -> soul restoration | 47 m, 5.2 s | 60 m, 6.7 s | 71 m, 7.8 s | 82 m, 9.1 s |
| Spawn -> memory wall | 40 m, 4.5 s | 53 m, 5.9 s | 66 m, 7.3 s | 91 m, 10.1 s |
| Longest walk end to end | 64 m, 7.2 s | 78 m, 8.6 s | 90 m, 10.0 s | 106 m, 11.8 s |
| Gap shore -> skull-volcano backdrop | ~39 m | 32 m | 21 m | 16 m |
