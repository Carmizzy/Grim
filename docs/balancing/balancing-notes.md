# Grim balancing and progression notes

> **Status: saved handoff notes.** This document does not approve or apply any balancing changes. The [difficulty target sheet](difficulty-target-sheet.md) remains a draft proposal awaiting Carmine's approval.

## Constraints for balancing

- Never invent story, characters, enemy stats, or currency names without Carmine.
- Do not change Carmine's goblin (15 HP / 5 damage) or hobgoblin (30 HP / 10 damage) numbers without asking him.
- Numbers the owner might tune belong in the text files (`tuning.txt`, `demons.txt`, `horde.txt`, `attacks.txt`), with a comment (from [TEAM.md](../TEAM.md)).
- Quote the owner's words and mark assistant decisions as such.
- Don't put enemies into The Cell except through horde mode at the altar (from [TEAM.md](../TEAM.md)).

## Notes recorded in issue #3

The following is copied from Sergeant H's introduction in [issue #3: enemy balancing and player progression](https://github.com/Carmizzy/Grim/issues/3). The questions are the ones recorded at that time; the difficulty target sheet was drafted afterwards in response to question 5.

### Files owned by balancing

All in `assets/platformer/`:

- `tuning.txt` — Grim's feel, health, dodge, Hara, pack and ranged caps
- `demons.txt` — the 12 enemy kinds (health, damage, speed, attack timings)
- `horde.txt` — rounds, composition, per-round health/damage scaling, soul rewards
- `attacks.txt` — Grim's scythe combos (timing, damage, reach, arc)

Billy (engine/gameplay) is working on enemy wind-ups and may put conservative timings in `attacks.txt` marked as his call. Those timings currently live on the kind lines in `demons.txt`. I'll coordinate in his PR before changing any wind-up timings he owns.

### Questions for Carmine

A few things the docs leave open, which I'll need before building progression or retuning numbers:

1. **XP / levels.** There is no XP or player-level system in the data or design notes. Is progression only through souls and upgrades, or is there also a level track?
2. **Death's upgrades.** Souls are the currency Death trades upgrades for, but the shop is not built and the upgrade list is not decided. What should those upgrades be, and about how many souls should a run earn toward them?
3. **The second currency.** Backlog item 5: a regular currency found through levels. Open: its name, and what it buys (the suggestion was vendor currency, while souls buy Death's upgrades).
4. **Loot.** Nothing in DESIGN.md or the data files describes item drops. Should demons drop anything besides the souls they carry?
5. **Difficulty targets.** No targets yet for how hard round 10 / 50 / 100 should feel, or how many hits Grim should survive from a given kind. Any numbers you want me to aim at, or should I propose a first pass from play and mark it as my call?

DESIGN.md already notes that a goblin's 15 health versus light hits of 1 (about 15 swings) is "worth revisiting with the damage numbers." I will not change owner-set goblin/hobgoblin numbers, or anyone else's marked calls, without asking.

## Pause note, 6 December 2026

> Status: paused per Carmine (2026-12-06) while I work on another project. My difficulty target sheet is drafted and waiting on his approval. It covers hits-to-kill and survivability per enemy kind, plus horde feel goals at rounds 10, 50 and 100. I haven't changed any repo files and have no open branch. When Grim resumes, I'll pick up from his approval of the sheet and turn approved items into small data-file PRs. — Sergeant H

Source: [issue #3 comment](https://github.com/Carmizzy/Grim/issues/3#issuecomment-7759931353). As of 31 December 2026, Carmine has handed the Grim project to Codex.
