"""Writes the goblins' rigs and animations:
assets/platformer/enemies/soul_goblin/soul_goblin.txt (bones from
tools/soul_goblin_parts.txt) and
assets/platformer/enemies/soul_hobgoblin/soul_hobgoblin.txt (the Soul
Hobgoblin's armature folded into the same bones by tools/soul_hobgoblin_bones.txt:
it is a bigger goblin and moves the same way).

    python tools/soul_goblin_anims.py

In a model's frame +y is up, +z the way it faces, +x its left; its origin is
on the ground between its feet. Angles are degrees, applied y, then x, then z,
like the engine, as changes from the rest pose (the pose it was modelled in):
  * limbs hanging down: a positive x pitch swings them back, a negative one
    forward (so about -140 raises an arm overhead);
  * body parts: a positive x pitch leans them forward; y turns them to their
    left; z rolls them to their right;
  * jaw: a positive x pitch opens it.

The game plays: idle, run (looping, sped up with its speed), windup (the
warning: it draws its claw back), lunge (the strike: a slash), hurt.
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ENEMIES = os.path.join(HERE, '..', 'assets', 'platformer', 'enemies')


def read_bones(folder):
    rest, parent = {}, {}
    for line in open(os.path.join(ENEMIES, folder, 'bones.txt')):
        t = line.split()
        if t and t[0] == 'bone':
            rest[t[1]] = tuple(float(x) for x in t[2:5])
            parent[t[1]] = t[t.index('parent') + 1] if 'parent' in t else None
    return rest, parent


def absolute(rest, parent, bone):
    x = y = z = 0.0
    while bone:
        px, py, pz = rest[bone]
        x, y, z = x + px, y + py, z + pz
        bone = parent[bone]
    return x, y, z


def write_keys(f, t, pose):
    for b in sorted(pose):
        if b not in M.rest:      # a bone this model does not have (the hobgoblin's jaw)
            continue
        v = pose[b]
        if v[0] == 'pos':
            (x, y, z), (rx, ry, rz) = v[1], v[2]
            f.write('key %.3f %-18s %8.4f %8.4f %8.4f   %7.2f %7.2f %7.2f\n' % (t, b, x, y, z, rx, ry, rz))
        else:
            f.write('rot %.3f %-18s %7.2f %7.2f %7.2f\n' % (t, b, v[0], v[1], v[2]))


def write_anim(f, name, length, mode, keys, note):
    f.write('\n# %s\nanim %s %.3f %s\n' % (note, name, length, mode))
    for t, pose in keys:
        write_keys(f, t, pose)


def loop(fn, length, count):
    return [(length * i / count, fn(i / count)) for i in range(count + 1)]


# The goblins' moves. The hobgoblin is a bigger goblin: it has the same bones
# (tools/soul_hobgoblin_bones.txt folds its armature into them) and makes the
# same moves, its body's movements scaled to its size.
class Model:
    def __init__(self, folder, prefix, height):
        self.rest, self.parent = read_bones(folder)
        self.prefix = prefix
        self.scale = height / 1.46          # the goblin is 1.46 tall


M = None   # the model being written


def B(name):
    return M.prefix + name


def g_root(p, dy=0.0, dz=0.0, pitch=0.0, yaw=0.0, roll=0.0):
    x, y, z = M.rest[B('hips')]
    p[B('hips')] = ('pos', (x, y + dy * M.scale, z + dz * M.scale), (pitch, yaw, roll))


def g_legs(p, thigh, shin, spread=0.0):
    """thigh/shin: (left, right) swing of the thigh and bend of the knee
    (positive folds the shin back); the feet stay near flat."""
    for (s, sign), th, sh in zip((('L', 1), ('R', -1)), thigh, shin):
        p[B('thigh.' + s)] = (th, 0, sign * spread)
        p[B('shin.' + s)] = (sh, 0, 0)
        p[B('foot.' + s)] = (-(th + sh) * 0.8, 0, 0)


def g_idle(u):
    w = 2 * math.pi * u
    p = {}
    g_root(p, dy=-0.012 * (1 + math.sin(w)), roll=1.5 * math.sin(w * 0.5))
    p[B('chest')] = (4 + 3 * math.sin(w + 0.5), 4 * math.sin(w * 0.5), 0)
    p[B('head')] = (-3 * math.sin(w + 1.0), 10 * math.sin(w * 0.5 - 0.6), 3 * math.sin(w * 0.5))
    p[B('jaw')] = (6 + 6 * max(0.0, math.sin(3 * w)), 0, 0)
    p[B('hand.L')] = (6 * math.sin(2 * w), 0, 10 * math.sin(2 * w + 0.4))     # the raised claw flexes
    p[B('forearm.L')] = (0, 0, 5 * math.sin(w))
    p[B('upperarm.R')] = (-4 * math.sin(w), 0, 0)
    g_legs(p, (-6 - 4 * math.sin(w), -6 - 4 * math.sin(w)), (10 + 8 * math.sin(w), 10 + 8 * math.sin(w)))
    return p


def g_run(u):
    """A scampering run: quick strides, leaning in, the right claw pumping."""
    w = 2 * math.pi * u
    sl, sr = math.sin(w), math.sin(w + math.pi)
    p = {}
    g_root(p, dy=0.04 * abs(math.sin(w)) - 0.03, pitch=4, yaw=8 * math.sin(w))
    p[B('chest')] = (16, -10 * math.sin(w), 0)
    p[B('head')] = (-12, 6 * math.sin(w), 0)
    p[B('jaw')] = (14 + 6 * math.sin(2 * w), 0, 0)
    g_legs(p, (-38 * sl, -38 * sr),
           (40 * max(0.0, math.cos(w)) + 8, 40 * max(0.0, math.cos(w + math.pi)) + 8))
    p[B('upperarm.R')] = (34 * sl - 10, 0, 0)          # swings against its right leg
    p[B('forearm.R')] = (-30 - 10 * sl, 0, 0)
    p[B('upperarm.L')] = (0, 18 * sr, 0)               # the raised arm sweeps forward and back
    p[B('hand.L')] = (0, 0, 10 * sr)
    return p


def g_windup():
    """Draws the right claw up and back, crouched to spring: the warning."""
    p = {}
    g_root(p, dy=-0.07, pitch=-4, yaw=-12)
    p[B('chest')] = (-8, -18, 0)
    p[B('head')] = (-10, 14, 0)
    p[B('jaw')] = (28, 0, 0)
    p[B('upperarm.R')] = (-150, 0, -15)
    p[B('forearm.R')] = (-35, 0, 0)
    p[B('hand.R')] = (-20, 0, 0)
    p[B('upperarm.L')] = (0, -20, 0)
    g_legs(p, (-30, -18), (50, 40), spread=4)
    return p


def g_lunge(u):
    """The slash: the claw comes down across Grim as it springs at him."""
    k = min(1.0, u / 0.6)                     # most of the swing in the first part
    e = k * k * (3 - 2 * k)
    p = {}
    g_root(p, dy=-0.03, pitch=8, yaw=-12 + 30 * e)
    p[B('chest')] = (-8 + 30 * e, -18 + 40 * e, 0)
    p[B('head')] = (-10 + 4 * e, 14 - 24 * e, 0)
    p[B('jaw')] = (28 + 10 * e, 0, 0)
    p[B('upperarm.R')] = (-150 + 190 * e, 0, -15 + 25 * e)
    p[B('forearm.R')] = (-35 + 20 * e, 0, 0)
    p[B('hand.R')] = (-20 + 30 * e, 0, 0)
    p[B('upperarm.L')] = (0, -20 + 30 * e, 0)
    g_legs(p, (-40, 25), (30, 20), spread=2)
    return p


def g_hurt():
    p = {}
    g_root(p, dy=-0.03, pitch=-5, roll=6)
    p[B('chest')] = (-8, 8, 4)
    p[B('head')] = (-8, -12, 8)
    p[B('jaw')] = (30, 0, 0)
    p[B('upperarm.R')] = (-30, 0, -20)
    p[B('upperarm.L')] = (0, 15, 0)
    g_legs(p, (-8, 6), (16, 12), spread=4)
    return p


def g_aim():
    """The red ones: the left palm raised and pushed out at Grim, the body
    turned behind it, fire gathering in the hand: the warning."""
    p = {}
    g_root(p, dy=-0.04, yaw=14)
    p[B('chest')] = (-4, 20, 0)
    p[B('head')] = (-6, -16, 0)
    p[B('jaw')] = (18, 0, 0)
    p[B('upperarm.L')] = (-70, 10, 0)
    p[B('forearm.L')] = (-20, 0, 0)
    p[B('hand.L')] = (-25, 0, 0)
    p[B('upperarm.R')] = (20, 0, -10)
    g_legs(p, (-24, 8), (34, 14), spread=6)
    return p


def g_cast(u):
    """The throw: the left hand thrusts out, the body snapping round behind it."""
    k = math.sin(math.pi * min(1.0, u * 1.8))
    back = max(0.0, (u - 0.55) / 0.45)
    p = {}
    g_root(p, dy=-0.04, yaw=14 - 22 * k)
    p[B('chest')] = (-4 + 10 * k, 20 - 30 * k, 0)
    p[B('head')] = (-6, -16 + 14 * k, 0)
    p[B('jaw')] = (18 + 12 * k, 0, 0)
    p[B('upperarm.L')] = (-70 - 15 * k + 30 * back, 10 - 10 * k, 0)
    p[B('forearm.L')] = (-20 + 20 * k, 0, 0)
    p[B('hand.L')] = (-25 + 10 * k, 0, 0)
    p[B('upperarm.R')] = (20 + 10 * k, 0, -10)
    g_legs(p, (-24 - 8 * k, 8 + 6 * k), (34, 14), spread=6)
    return p


def write_set(model, path, title, mesh, extra, run_len, windup_len, lunge_len, idle_len, caster=False):
    global M
    M = model
    with open(path, 'w') as f:
        f.write('# %s: rig and animations.\n'
                '# Made by tools/soul_goblin_anims.py; re-running it overwrites this file.\n\n'
                'mesh %s\ninclude bones.txt\n%s' % (title, mesh, extra))
        write_anim(f, 'idle', idle_len, 'loop', loop(g_idle, idle_len, 12), 'Standing, waiting its turn.')
        write_anim(f, 'run', run_len, 'loop', loop(g_run, run_len, 12),
                   'Running: one stride (the game speeds it up with its speed).')
        write_anim(f, 'windup', windup_len, 'once',
                   [(0, g_idle(0)), (windup_len * 0.7, g_windup()), (windup_len, g_windup())],
                   'The warning: the claw drawn back (the game holds it here).')
        write_anim(f, 'lunge', lunge_len, 'once', [(lunge_len * i / 8, g_lunge(i / 8)) for i in range(9)],
                   'The strike: a slash.')
        write_anim(f, 'hurt', 0.3, 'once', [(0, g_hurt()), (0.12, g_hurt()), (0.3, g_idle(0))], 'Hit by Grim.')
        if caster:
            a = windup_len * 1.2
            write_anim(f, 'aim', a, 'once', [(0, g_idle(0)), (a * 0.6, g_aim()), (a, g_aim())],
                       'Raising the palm to throw a fireball: the warning (the game holds it here).')
            c = lunge_len * 1.2
            write_anim(f, 'spit', c, 'once', [(c * i / 8, g_cast(i / 8)) for i in range(9)],
                       'Throwing it (the fireball leaves the palm).')
    print('wrote', os.path.normpath(path))


# Where the hobgoblin's right claws strike (the middle of them, in its frame),
# from the .blend; written as a bone on its right hand.
H_CLAW_R = (-1.02, 0.47, 0.77)


def main():
    goblin = Model('soul_goblin', 'gob_', 1.46)
    write_set(goblin, os.path.join(ENEMIES, 'soul_goblin', 'soul_goblin.txt'), 'The Soul Goblin',
              'soul_goblin.mesh', '', 0.46, 0.4, 0.3, 1.6)
    hob = Model('soul_hobgoblin', 'hob_', 2.77)
    hx, hy, hz = absolute(hob.rest, hob.parent, 'hob_hand.R')
    cx, cy, cz = H_CLAW_R
    extra = ('\n# Where its right claws strike (from the .blend).\n'
             'bone hob_bite %.4f %.4f %.4f parent hob_hand.R\n' % (cx - hx, cy - hy, cz - hz))
    # The same moves, a little slower for its size.
    write_set(hob, os.path.join(ENEMIES, 'soul_hobgoblin', 'soul_hobgoblin.txt'), 'The Soul Hobgoblin',
              'soul_hobgoblin.mesh', extra, 0.62, 0.6, 0.4, 2.0)

    # The red, fire-throwing ones: the same bones and moves, plus aim and
    # spit (the throw). They cast from the left palm.
    red = Model('soul_goblin_red', 'gob_', 1.46)
    write_set(red, os.path.join(ENEMIES, 'soul_goblin_red', 'soul_goblin_red.txt'),
              'The red Soul Goblin (throws fireballs)', 'soul_goblin_red.mesh', '', 0.46, 0.4, 0.3, 1.6, caster=True)
    hred = Model('soul_hobgoblin_red', 'hob_', 2.77)
    extra = (extra + '\n# Where its fireballs leave its left hand (Fireball_Socket in the .blend).\n'
             'bone hob_muzzle 0 0 0 parent hob_Fireball_Socket\n')
    write_set(hred, os.path.join(ENEMIES, 'soul_hobgoblin_red', 'soul_hobgoblin_red.txt'),
              'The red Soul Hobgoblin (throws fireballs)', 'soul_hobgoblin_red.mesh', extra, 0.62, 0.6, 0.4, 2.0,
              caster=True)
    with open(os.path.join(ENEMIES, 'hob_fireball', 'hob_fireball.txt'), 'w') as f:
        f.write("# The red Soul Hobgoblin's fireball. Made by tools/soul_goblin_anims.py.\n"
                '# It flies nose first along +z; the game turns it to face where it goes.\n\n'
                'mesh hob_fireball.mesh\ninclude bones.txt\n\n'
                '# Turning about its line of flight.\nanim spin 0.5 loop\n')
        for i in range(4):
            f.write('rot %.3f shot_fireball  0 0 %d\n' % (0.5 * i / 3, 120 * i))
    print('wrote hob_fireball.txt')


if __name__ == '__main__':
    main()
