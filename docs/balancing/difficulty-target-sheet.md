# Grim difficulty targets

> **Status: DRAFT / PROPOSAL — awaiting Carmine's approval.** All proposed values in this sheet are unapproved and have not been applied to the game data files.

A proposal for Carmine: how many hits each of the 12 kinds should take to die, how many Grim should survive, and how horde rounds 10, 50 and 100 should feel. Every current figure is computed from the live data files. Nothing in the repo has been changed.

Exported from Sergeant H's difficulty target sheet (Page created 28 November 2026). Figures described as "current" or "today" are the baseline at the time the sheet was written.

## Contents

- [The picture today](#the-picture-today)
- [Current state](#current-state)
- [Proposed targets](#proposed-targets)
- [Horde feel at 10, 50 and 100](#horde-feel-at-10-50-and-100)
- [The key lever](#the-key-lever)
- [What I need Carmine to approve](#what-i-need-carmine-to-approve)

> **Raise Grim's and Hara's damage. Leave Carmine's enemy health numbers where they are.**
>
> Fodder already dies in two or three lights. Mid and elite kinds, and the late horde, take too many swings because every light and every Hara fireball does 1. A round-100 boss is 238 health: 238 light hits, about 76 seconds of connected swings. The plan: triple scythe and Hara damage, raise only bat and hound health so they still take two or three lights, flatten horde health growth from +3% to +1% per round, and drop the boss multiplier from 3× to 2×.

## The picture today

Fodder already feels right. Everything bigger is a sponge, and late horde health growth turns the boss into a long chore. The figures below are from the data files on main after git pull (models have landed; the four stat files are unchanged).

| Metric | Value | Detail |
| --- | --- | --- |
| Round-100 boss light hits | 238 | About 76 seconds of connected swings |
| Lights to kill a goblin | 15 | Carmine's 15 health, lights do 1 |
| Lights to kill a bat or hound | 2–3 | Fodder is already in the right band |
| Round-100 boss under this proposal | 27 | About 9 seconds of connected swings |

CSV: [difficulty-targets-summary.csv](difficulty-targets-summary.csv).

## Current state

Health, attacks and damage from demons.txt. Light hits all do 1, heavies do 2 then 3 in the heavy combo (heavy_1, then heavy_2, then a new heavy starts), and Hara's fireball does 1 (attacks.txt, tuning.txt). Grim has 100 health. Hits survived means he still has health left after that many hits; the 0.9 s invulnerable window is not counted, so the clock is longer than the hit count. A three-hit light combo takes about 0.96 s if the first two swings cancel at next_from and the finisher plays out. Red Soul Cat breath does 6 per contact; i-frames mean a full 0.9 s breath is typically one hit if you stay in it.

| Kind | HP | Attacks (damage) | Light | Heavy | Hara | Grim survives |
| --- | --- | --- | --- | --- | --- | --- |
| Soul Bat | 2 | Bite 8 | 2 | 1 | 2 | 12 bites |
| Red Soul Bat | 2 | Fireball 10, melee bite 10 | 2 | 1 | 2 | 9 each |
| Soul Hound | 3 | Bite 14 | 3 | 2 | 3 | 7 bites |
| Red Soul Hound | 3 | Fireball 14 | 3 | 2 | 3 | 7 fireballs |
| Soul Goblin | 15 | Slash 5 | 15 | 6 | 15 | 19 slashes |
| Red Soul Goblin | 15 | Fireball 5 | 15 | 6 | 15 | 19 fireballs |
| Soul Hobgoblin | 30 | Slash 10 | 30 | 12 | 30 | 9 slashes |
| Red Soul Hobgoblin | 30 | Fireball 10 | 30 | 12 | 30 | 9 fireballs |
| Soul Cat | 8 | Pounce 8, sneak on his back 12 | 8 | 4 | 8 | 12 pounces, 8 sneaks |
| Red Soul Cat | 8 | Breath 6 | 8 | 4 | 8 | 16 breaths |
| Soul Bear | 20 | Charge bite 12, paw slash 9 | 20 | 8 | 20 | 8 bites, 11 slashes |
| Red Soul Bear | 20 | Charge bite 12, paw slash 9, back fireball 8 | 20 | 8 | 20 | 8 bites, 11 slashes, 12 fireballs |

CSV: [difficulty-targets-enemies.csv](difficulty-targets-enemies.csv).

> Grim's light hits do 1 and heavies 2 or 3, so a goblin takes about 15 light hits; worth revisiting with the damage numbers.
>
> — docs/DESIGN.md, Soul Goblin and Soul Hobgoblin

Goblin 15 health / 5 damage and hobgoblin 30 / 10 are Carmine's numbers. Bear health and damage are an inherited assistant call. Horde health is rounded to the nearest whole number after scaling; damage scaling is a float and is not rounded.

## Proposed targets

Targets are hits and rough swing time, not a new stat block. A light combo is three lights, about one second. After the damage lever below, most kinds land in these bands without changing Carmine's health numbers.

| Tier | Kinds | Lights to kill | About | Hits Grim survives |
| --- | --- | --- | --- | --- |
| Fodder | Soul Bat, Soul Hound, and the red of each | 2–3 lights, or 1 heavy | Under a second; packs are the threat | 8–12 on a typical hit (a hound's 14 already sits a little spicier, at 7) |
| Mid | Soul Cat, Soul Goblin, and the red of each | 4–6 lights (one to two combos) | About two seconds of attention | 8–12 on a real hit; a soft chip can sit higher |
| Elite | Soul Hobgoblin, Soul Bear, and the red of each | 7–9 lights (about three combos) | A fight you commit to, not a sponge | 6–8 on the big hit |
| Boss | Red Soul Bear at 2× its kind, on every 10th round | 12–15 lights at round 10; 18–24 at 50; 24–30 at 100 | A short spectacle plus dodge windows, not a minute of chopping | Same attacks as the red bear; later rounds get their bite from damage scaling, which I would leave |

CSV: [difficulty-targets-tiers.csv](difficulty-targets-tiers.csv).

| Kind | Today (lights) | Under this plan | Implied change | Whose number |
| --- | --- | --- | --- | --- |
| Soul Bat / red | 2 | 2 lights (still fodder) | Triple player damage, or it dies in one light; raise HP 2→6 | My proposal |
| Soul Hound / red | 3 | 3 lights (still fodder) | Same damage raise; raise HP 3→9 | My proposal |
| Soul Cat / red | 8 | 3 lights (snappy mid, one combo) | Leave HP at 8. A stalker should die quickly once you catch it. | My proposal to leave |
| Soul Goblin / red | 15 | 5 lights (in the 4–6 mid band) | Damage 1→3 only. HP 15 and damage 5 stay put. Survives 19 slashes is on the soft side; leave it unless you want goblins to punch harder. | Carmine's 15/5; his OK to leave or to buff their damage |
| Soul Hobgoblin / red | 30 | 10 lights (just over the 7–9 elite band) | Damage 1→3 only. HP 30 and damage 10 stay put. A slightly longer fight fits a bigger goblin. | Carmine's 30/10; his OK to leave |
| Soul Bear / red | 20 | 7 lights (in the 7–9 elite band) | Damage 1→3 only. Leave inherited HP 20 and 12/9/8 damage. | Inherited assistant call; no change needed |

CSV: [difficulty-targets-proposed-enemies.csv](difficulty-targets-proposed-enemies.csv).

### Chart data: light hits to kill by enemy kind

| Kind | Lights today | Lights under this plan |
| --- | --- | --- |
| Bat | 2 | 2 |
| Red bat | 2 | 2 |
| Hound | 3 | 3 |
| Red hound | 3 | 3 |
| Goblin | 15 | 5 |
| Red goblin | 15 | 5 |
| Hob. | 30 | 10 |
| Red hob. | 30 | 10 |
| Cat | 8 | 3 |
| Red cat | 8 | 3 |
| Bear | 20 | 7 |
| Red bear | 20 | 7 |

CSV: [difficulty-targets-light-hits-chart.csv](difficulty-targets-light-hits-chart.csv).

Light 1→3, Hara 1→3, heavies 2/3→6/9, so the current 1 : 2 : 3 damage ratio stays. Hara remains a little slower than the scythe (0.4 s per fireball versus about 0.2 s per chained light) but finally chips mid and elite kinds in a few shots, not fifteen or thirty.

## Horde feel at 10, 50 and 100

Horde health today, rounded after scaling, and boss health at three times the kind on top of that:

`HP = round ( base × (1 + 0.03 × (round − 1)) )`

| Setting | Current value |
| --- | --- |
| Health per round | +3% after round 1 (round 100: ×3.97) |
| Damage per round | +1% after round 1 (round 100: ×1.99) |
| Boss | Red Soul Bear at 3× kind health, every 10th round |
| Cap | 14 enemies alive at once; at most 2 melee and 2 ranged attackers |

CSV: [difficulty-targets-horde-scaling.csv](difficulty-targets-horde-scaling.csv).

| Round | Scale | Boss HP / lights today | Goblin lights today | Hobgoblin lights today | Under this plan (boss / goblin / hob) |
| --- | --- | --- | --- | --- | --- |
| 10 | HP ×1.27, dmg ×1.09 | 76 HP, 76 lights (~24 s) | 19 | 38 | 15 / 6 / 11 lights |
| 50 | HP ×2.47, dmg ×1.49 | 148 HP, 148 lights (~47 s) | 37 | 74 | 20 / 8 / 15 lights |
| 100 | HP ×3.97, dmg ×1.99 | 238 HP, 238 lights (~76 s) | 60 | 119 | 27 / 10 / 20 lights |

CSV: [difficulty-targets-horde.csv](difficulty-targets-horde.csv).

### Chart data: boss light hits across horde rounds

Units: lights. The original chart labels only some points; unlabeled points are left blank here.

| Chart point | Original axis label | Lights today | Under this plan |
| --- | --- | --- | --- |
| 1 | 1 | 60 | 14 |
| 2 | 10 | 76 | 15 |
| 3 |  | 94 | 16 |
| 4 | 30 | 112 | 18 |
| 5 |  | 130 | 19 |
| 6 | 50 | 148 | 20 |
| 7 |  | 166 | 22 |
| 8 | 70 | 184 | 23 |
| 9 |  | 202 | 24 |
| 10 |  | 220 | 26 |
| 11 | 100 | 238 | 27 |

CSV: [difficulty-targets-horde-chart.csv](difficulty-targets-horde-chart.csv).

The proposed line is the same player-damage raise, health growth flattened from +3% to +1% per round (round 100: about 2×, not 4×), and the boss multiplier moved from 3× to 2×. Both of those horde numbers are inherited assistant calls, not Carmine's. Damage growth and the 14-alive cap stay: late-run tension should come from harder hits and a full floor, not from a sponge. A round-100 hound bite would still be about 28 damage (Grim survives 3 if he eats them), which is a fair finale if he can dodge.

At round 100 a hobgoblin under this plan is 20 lights, a late mini-boss stretch above the elite band. We can tighten that after a play pass if it feels long.

## The key lever

Two ways to hit the same hit counts: raise what Grim and Hara deal, or lower mid and elite health. I recommend raising player damage.

### Raise Grim and Hara damage

- Carmine's goblin 15/5 and hobgoblin 30/10 stay, and both land in the target bands.
- Hara matters. She also does 1 today, so she is as slow as a light swing against a 30-health hobgoblin.
- The health ladder (2 < 3 < 8 < 15 < 20 < 30) stays as a readable size order.
- Bear 20, an inherited call, lands in the elite band with no change.

**Watch-outs**

- Bats and hounds would die in one light unless we raise their health to 6 and 9.
- Lights, heavies and Hara have to move together so the 1 : 2 : 3 ratio stays.

### Lower mid and elite health

- Fodder already matches the 2–3 light target, so bats and hounds would not need a health bump.
- The scythe's current 1-damage lights would stay as they are.

**Watch-outs**

- Needs Carmine's OK to cut goblin health 15→5–6 and hobgoblin 30→8–9.
- Hara still does 1, so she stays weak against anything big unless we buff her anyway.
- Horde health growth still has to be flattened, or the round-100 boss remains a sponge.

## What I need Carmine to approve

Recorded status as of 28 November 2026, Pacific Time. These items are awaiting his word. The reader cannot tick them here; I will update the page when he answers. This sheet does not touch enemy wind-up timings. I will coordinate with Billy before any of those move.

- [ ] Approve the hit-count bands: fodder 2–3 lights, mid 4–6, elite 7–9, boss 12–15 / 18–24 / 24–30 lights at rounds 10 / 50 / 100.
- [ ] Raise player damage as the main lever: lights 1→3, Hara 1→3, heavies 2/3→6/9 (my proposal).
- [ ] Raise bat health 2→6 and hound health 3→9 so fodder still takes 2–3 lights after that (my proposal). Leave cat 8 and bear 20.
- [ ] Leave goblin 15/5 and hobgoblin 30/10 (Carmine's numbers). Optional: should a goblin's 5-damage hit punch harder? Grim survives 19 of them today.
- [ ] Flatten horde health growth from +3% to +1% per round, and drop the boss multiplier from 3× to 2× (both inherited assistant calls). Keep +1% damage per round and the 14-alive cap.
- [ ] After approval, change only the data files, one concern per pull request. No invented stats beyond what was approved.

## Sources

- [`assets/platformer/demons.txt`](../../assets/platformer/demons.txt)
- [`assets/platformer/horde.txt`](../../assets/platformer/horde.txt)
- [`assets/platformer/tuning.txt`](../../assets/platformer/tuning.txt)
- [`assets/platformer/attacks.txt`](../../assets/platformer/attacks.txt)
- [`docs/DESIGN.md`](../../docs/DESIGN.md)
- [`docs/TEAM.md`](../../docs/TEAM.md)
