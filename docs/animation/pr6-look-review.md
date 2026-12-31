# PR #6 look review

Saved from Pete's [comment on PR #6](https://github.com/Carmizzy/Grim/pull/6#issuecomment-7275596525)
(30 Nov 2026). This review applies to the PR head named below and did not change
any timings. The preview stills are not included; see the
[animation notes index](README.md).

Pete (animation). Looked at PR head `10eab6e` with the real models from main `dc30619` copied in. `rig_preview` and `scene_preview` (`SCENE_LEVEL=level1.txt`). Times below are from `demons.txt`. I did not change any timing or invent a tell.

Soul Bat (`windup=0.45`, `strike=0.12`, mouth arrives about 0.25 s). The rear is easy to read: wings high, head tipped up, jaw wide open. That is the warning. The dive at 0.00, at 0.12 when the bite is allowed, and at 0.25 when the mouth would reach a waiting Grim, is already a committed dive, head forward, jaw still open. I agree the rear is the readable warning. One difference from the stills already in the PR body: the three dive frames are not nearly the same — from 0.00 to 0.12 the wings sweep from more open to streamed back. In `scene_preview bat` I saw that rear, then the dive, and Grim’s health first drop as the bat reached him, about a quarter-second into the lunge, in line with the file.

Soul Hound (`strike=0.12`, mouth about 0.18 s). The crouch is the tell: chest low, jaw open. The pounce is stretched, forelegs reaching, jaw still wide, and it looks committed from its first frame.

Soul Goblin (`strike=0.08`). The warning is the crouch with the right claw drawn up beside the head. At 0.08, when the hit can land, the claw is already out in front and coming across.

Soul Bear paw (`slash_windup=0.45`, `slash_strike=0.10`, so the paw can hurt at about 0.55 s). At 0.45 the left paw is up by the head, claws showing — easy to read. At 0.55 it has started coming forward. At 0.70 it is through the swipe and back down. The hit opens while the paw is on its way across. `slash_r` is the same on the other side. The red bear is the real red mesh, same poses.

Soul Bear charge (`strike=0.18`, mouth arrives about 0.50 s). The warning pose is still the shared crouch, jaw open, on all fours. The gallop already looks committed at 0.00. The mouth-arrive time is the charge covering the distance, not a unique clip pose (the `lunge` clip is a 0.44 s loop). In `scene_preview bears` the red bear holds that crouch, then charges; Grim’s health first drops about 0.50 s after the gallop starts, when the bear has reached him, and the two back fireballs fan out. That scenario starts at charge range, so it does not show a paw slash.

All four kinds drew as the real LFS meshes, not a missing-file fallback. I did not see obvious cracks or paws clearly buried in the floor on these stills. The owner’s four open questions I am leaving with the owner.
