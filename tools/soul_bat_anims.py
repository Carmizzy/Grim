"""Writes the Soul Bats' rigs and animations: the melee Soul Bat
(enemies/soul_bat/soul_bat.txt), the red fireball variant
(enemies/soul_bat_red/soul_bat_red.txt, same bones, plus a muzzle socket),
and the fireball itself (enemies/fireball/fireball.txt).

    python tools/soul_bat_anims.py

Its bones come from tools/soul_bat_parts.txt: each wing has an upper arm, a
wrist and four fingers (each carrying its membrane panel), so it folds and
spreads like a fan; each foot has its front toes on their own bone. In its frame +y is up, +z the
way it faces, +x its left. It hangs upright in the air with its wings spread
out to the sides. Angles are degrees, applied y, then x, then z, like the
engine:
  * wings: a positive z roll lifts the left wing, a negative one the right;
    a positive y turn sweeps the left wing back, a negative one the right,
  * body, head: a positive x pitch tips them forward,
  * jaw: a positive x pitch opens it;
  * fingers fold down towards the body in the wing's plane (z roll);
    toes: a positive x pitch clenches them.

The game plays: fly (looping), windup (the warning before it bites), lunge
(the bite), aim (the warning before it spits), spit (the shot), hurt (when
Grim hits it).
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ENEMIES = os.path.join(HERE, '..', 'assets', 'platformer', 'enemies')
DIR = os.path.join(ENEMIES, 'soul_bat')


def rest_positions():
    rest = {}
    for line in open(os.path.join(DIR, 'bones.txt')):
        t = line.split()
        if t and t[0] == 'bone':
            rest[t[1]] = tuple(float(x) for x in t[2:5])
    return rest


REST = rest_positions()


# How far each of the four fingers folds (degrees, in the wing's plane, down
# towards the body) and trails back when the wing is fully folded: the outer
# fingers most, like a closing fan.
FINGER_FOLD = (34, 24, 13, 4)
FINGER_TRAIL = (14, 10, 6, 2)


def wings(p, arm, hand, sweep=0.0, hand_sweep=0.0, fold=0.0):
    """Both wings, mirrored: arm and hand rolls (up positive), sweep back;
    fold closes the fingers like a fan (1 folded, 0 as modelled, a little
    below 0 spread wider)."""
    p['bat_wing_arm.L'] = (0, sweep, arm)
    p['bat_wing_hand.L'] = (0, hand_sweep, hand)
    p['bat_wing_arm.R'] = (0, -sweep, -arm)
    p['bat_wing_hand.R'] = (0, -hand_sweep, -hand)
    for k in range(4):
        p['bat_finger%d.L' % (k + 1)] = (0, fold * FINGER_TRAIL[k], -fold * FINGER_FOLD[k])
        p['bat_finger%d.R' % (k + 1)] = (0, -fold * FINGER_TRAIL[k], fold * FINGER_FOLD[k])


def toes(p, curl):
    """Both feet's front toes: positive clenches the claws, negative opens them."""
    p['bat_toes.L'] = (curl, 0, 0)
    p['bat_toes.R'] = (curl, 0, 0)


def fly(u):
    """u 0..1 through one wingbeat, the way bats fly: a quick down stroke
    (the first 40%), then a slower up stroke with the hand of the wing
    folding back and in, so it does not push air back down. The body rises
    just after each down stroke; tail and legs follow a beat behind."""
    down = 0.4
    if u < down:
        t = u / down
        beat = math.cos(math.pi * t)          # +1 wings up .. -1 wings down
        fold = -0.12 * math.sin(math.pi * t)  # fingers spread wide as it pushes down
    else:
        t = (u - down) / (1 - down)
        beat = -math.cos(math.pi * t)
        fold = math.sin(math.pi * t)          # 0 .. 1 .. 0 over the up stroke
    w = 2 * math.pi * u
    p = {}
    wings(p, 34 * beat, 16 * beat - 26 * max(0.0, fold), sweep=6 * beat + 8 * max(0.0, fold),
          hand_sweep=24 * max(0.0, fold), fold=fold)
    toes(p, 12 + 10 * math.sin(w - 2.8))
    lift = 0.05 * math.cos(w - 2 * math.pi * (down + 0.05))
    p['bat_body'] = ('pos', (0, lift, 0), (4 + 4 * (1 - beat) * 0.5, 0, 0))
    p['bat_head'] = (-3 - 3 * (1 - beat) * 0.5, 0, 0)    # the head stays steadier than the body
    p['bat_jaw'] = (6 + 4 * max(0.0, math.sin(w * 0.5)), 0, 0)
    p['bat_tail'] = (10 * math.sin(w - 1.6), 0, 0)
    for s_, sign in (('L', 1), ('R', -1)):
        p['bat_leg.' + s_] = (12 + 9 * math.sin(w - 2.0), 0, sign * 4)
        p['bat_foot.' + s_] = (18 + 12 * math.sin(w - 2.6), 0, 0)
    return p


def windup():
    """Rearing back to bite: wings raised high and swept back, head back,
    jaw wide, legs drawn up. This is the warning."""
    p = {}
    wings(p, 62, 30, sweep=30, hand_sweep=20, fold=0.45)
    toes(p, -14)                              # claws open, ready
    p['bat_body'] = ('pos', (0, 0.08, -0.06), (-22, 0, 0))
    p['bat_head'] = (-14, 0, 0)
    p['bat_jaw'] = (42, 0, 0)
    p['bat_tail'] = (-20, 0, 0)
    for s, sign in (('L', 1), ('R', -1)):
        p['bat_leg.' + s] = (-30, 0, sign * 10)
        p['bat_foot.' + s] = (-20, 0, 0)
    return p


def lunge(u):
    """Diving in to bite: body tipped forward, wings swept back and beating
    hard, jaw wide open, then snapping shut at the end."""
    w = 2 * math.pi * u * 2
    p = {}
    wings(p, 10 + 25 * math.cos(w), 5 + 15 * math.cos(w - 0.8), sweep=45, hand_sweep=25,
          fold=0.55 + 0.25 * math.cos(w - 0.8))
    toes(p, -16 if u < 0.6 else -16 + 66 * (u - 0.6) / 0.4)   # claws open, then clench as it strikes
    p['bat_body'] = ('pos', (0, 0, 0.05), (34, 0, 0))
    p['bat_head'] = (10, 0, 0)
    p['bat_jaw'] = (48 if u < 0.7 else 48 - 40 * (u - 0.7) / 0.3, 0, 0)
    p['bat_tail'] = (-10, 0, 0)
    for s, sign in (('L', 1), ('R', -1)):
        p['bat_leg.' + s] = (40, 0, sign * 6)   # trailing behind
        p['bat_foot.' + s] = (30, 0, 0)
    return p


def aim():
    """Drawing breath to spit: head reared back, jaw opening wide, wings held
    high and spread. This is the warning."""
    p = {}
    wings(p, 48, 26, sweep=-10, hand_sweep=-8, fold=0.1)
    toes(p, 6)
    p['bat_body'] = ('pos', (0, 0.05, -0.04), (-14, 0, 0))
    p['bat_head'] = (-26, 0, 0)
    p['bat_jaw'] = (46, 0, 0)
    p['bat_tail'] = (-14, 0, 0)
    for s, sign in (('L', 1), ('R', -1)):
        p['bat_leg.' + s] = (-18, 0, sign * 8)
        p['bat_foot.' + s] = (-12, 0, 0)
    return p


def spit():
    """The shot: head thrust forward, jaw wide, wings snapping down."""
    p = {}
    wings(p, -20, -12, sweep=10, hand_sweep=6, fold=-0.1)
    toes(p, 18)
    p['bat_body'] = ('pos', (0, -0.02, 0.05), (16, 0, 0))
    p['bat_head'] = (18, 0, 0)
    p['bat_jaw'] = (40, 0, 0)
    p['bat_tail'] = (12, 0, 0)
    for s, sign in (('L', 1), ('R', -1)):
        p['bat_leg.' + s] = (24, 0, sign * 6)
        p['bat_foot.' + s] = (18, 0, 0)
    return p


def hurt():
    """Struck: knocked back, wings flung wide, jaw open in a shriek."""
    p = {}
    wings(p, 45, -10, sweep=-15, hand_sweep=-10, fold=-0.15)
    toes(p, -22)
    p['bat_body'] = ('pos', (0, 0.04, -0.05), (-28, 0, 8))
    p['bat_head'] = (-20, 0, 6)
    p['bat_jaw'] = (36, 0, 0)
    p['bat_tail'] = (20, 0, 0)
    for s, sign in (('L', 1), ('R', -1)):
        p['bat_leg.' + s] = (-20, 0, sign * 18)
        p['bat_foot.' + s] = (-10, 0, 0)
    return p


def write_keys(f, t, pose):
    for b in sorted(pose):
        v = pose[b]
        if v[0] == 'pos':
            (dx, dy, dz), (x, y, z) = v[1], v[2]
            rx, ry, rz = REST[b]
            f.write('key %.3f %-16s %8.4f %8.4f %8.4f   %7.2f %7.2f %7.2f\n' % (t, b, rx + dx, ry + dy, rz + dz, x, y, z))
        else:
            f.write('rot %.3f %-16s %7.2f %7.2f %7.2f\n' % (t, b, v[0], v[1], v[2]))


def write_bat(path, mesh, title):
    with open(path, 'w') as f:
        f.write('# %s: rig and animations.\n'
                '# Made by tools/soul_bat_anims.py; re-running it overwrites this file, so make\n'
                '# lasting changes in the script.\n\n' % title)
        f.write('mesh %s\ninclude bones.txt\n\n' % mesh)
        beat = 0.34
        f.write('# Hovering: one wingbeat.\nanim fly %.2f loop\n' % beat)
        for i in range(17):
            write_keys(f, beat * i / 16, fly(i / 16))
        f.write('\n# The warning before it bites: it rears back (the game holds it here).\n'
                'anim windup 0.45 once\n')
        for t, pose in ((0.0, fly(0)), (0.25, windup()), (0.45, windup())):
            write_keys(f, t, pose)
        f.write('\n# The bite: it dives at Grim.\nanim lunge 0.35 once\n')
        for i in range(8):
            write_keys(f, 0.35 * i / 7, lunge(i / 7))
        f.write('\n# The warning before it spits: it draws back (the game holds it here).\n'
                'anim aim 0.6 once\n')
        for t, pose in ((0.0, fly(0)), (0.3, aim()), (0.6, aim())):
            write_keys(f, t, pose)
        # It starts from the aim pose and thrusts forward; the game lets the
        # fireball go at the peak of the thrust (spit_at= in demons.txt, 0.08).
        f.write('\n# The shot: from the aim pose it thrusts its head forward and lets go.\nanim spit 0.4 once\n')
        for t, pose in ((0.0, aim()), (0.08, spit()), (0.16, spit()), (0.4, fly(0.25))):
            write_keys(f, t, pose)
        f.write('\n# Hit by Grim.\nanim hurt 0.3 once\n')
        for t, pose in ((0.0, hurt()), (0.12, hurt()), (0.3, fly(0.25))):
            write_keys(f, t, pose)
    print('wrote', os.path.normpath(path))


def write_fireball(path):
    with open(path, 'w') as f:
        f.write('# The red Soul Bat\'s fireball. Made by tools/soul_bat_anims.py.\n'
                '# It flies nose first along +z; the game turns it to face where it goes.\n\n'
                'mesh fireball.mesh\ninclude bones.txt\n\n'
                '# Turning about its line of flight.\nanim spin 0.5 loop\n')
        for i, a in enumerate((0, 120, 240, 360)):
            f.write('rot %.3f shot_fireball  0 0 %d\n' % (0.5 * i / 3, a))
    print('wrote', os.path.normpath(path))


def main():
    write_bat(os.path.join(DIR, 'soul_bat.txt'), 'soul_bat.mesh', 'The Soul Bat (melee: it bites)')
    write_bat(os.path.join(ENEMIES, 'soul_bat_red', 'soul_bat_red.txt'), 'soul_bat_red.mesh',
              'The red Soul Bat (ranged: it spits fireballs)')
    write_fireball(os.path.join(ENEMIES, 'fireball', 'fireball.txt'))


if __name__ == '__main__':
    main()
