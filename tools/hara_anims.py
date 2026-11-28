"""Writes assets/platformer/hara/hara.txt: Hara's rig and animations.

    python tools/hara_anims.py

Hara is her own model, drawn riding on Grim's shoulder (see ReaperScene), so
Grim can appear without her and she can later appear without him.

Her bones come from tools/hara_parts.txt. In her frame +y is up, +z is the way
she faces, +x her left; her legs stick out sideways and her tail runs back
along -z. Angles are degrees, applied y (turn), then x (pitch), then z (roll),
like the engine. For her chains:
  * neck and head: a negative x pitch lifts the bone (it points along +z),
  * tail: a positive x pitch lifts it (it points along -z),
  * left legs: a negative z roll lowers them, right legs a positive one.
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'assets', 'platformer', 'hara', 'hara.txt')

NECK = ['hara_neck_%d' % k for k in range(1, 6)]
TAIL = ['hara_tail_%d' % k for k in range(1, 25)]
LEGS = [(end, side) for end in ('front', 'hind') for side in 'LR']


# --- A little forward kinematics, to point her legs where they should go.

def _rx(a):
    c, s = math.cos(a), math.sin(a)
    return [[1, 0, 0], [0, c, -s], [0, s, c]]


def _ry(a):
    c, s = math.cos(a), math.sin(a)
    return [[c, 0, s], [0, 1, 0], [-s, 0, c]]


def _rz(a):
    c, s = math.cos(a), math.sin(a)
    return [[c, -s, 0], [s, c, 0], [0, 0, 1]]


def _mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def _t(a):
    return [list(r) for r in zip(*a)]


def _apply(m, v):
    return [sum(m[i][k] * v[k] for k in range(3)) for i in range(3)]


def _norm(v):
    n = math.sqrt(sum(x * x for x in v))
    return [x / n for x in v]


def euler_m(deg):
    """The engine's rotation for (x, y, z) degrees: y, then x, then z."""
    x, y, z = (math.radians(d) for d in deg)
    return _mul(_ry(y), _mul(_rx(x), _rz(z)))


def to_euler(m):
    """Degrees (x, y, z) giving the matrix m in the engine's order."""
    x = math.asin(max(-1.0, min(1.0, -m[1][2])))
    y = math.atan2(m[0][2], m[2][2])
    z = math.atan2(m[1][0], m[1][1])
    return tuple(math.degrees(v) for v in (x, y, z))


def aim_local(parent_world, rest_dir, want):
    """Local angles turning a bone whose child lies along rest_dir so that it
    points along want (both in Hara's frame), taking the shortest turn."""
    d = _norm(_apply(_t(parent_world), _norm(want)))
    r = _norm(rest_dir)
    axis = [r[1] * d[2] - r[2] * d[1], r[2] * d[0] - r[0] * d[2], r[0] * d[1] - r[1] * d[0]]
    sa = math.sqrt(sum(x * x for x in axis))
    ca = sum(a * b for a, b in zip(r, d))
    if sa < 1e-9:
        return (0.0, 0.0, 0.0), parent_world
    k = [x / sa for x in axis]
    ang = math.atan2(sa, ca)
    c, s, v = math.cos(ang), math.sin(ang), 1 - math.cos(ang)
    m = [[c + k[0] * k[0] * v, k[0] * k[1] * v - k[2] * s, k[0] * k[2] * v + k[1] * s],
         [k[1] * k[0] * v + k[2] * s, c + k[1] * k[1] * v, k[1] * k[2] * v - k[0] * s],
         [k[2] * k[0] * v - k[1] * s, k[2] * k[1] * v + k[0] * s, c + k[2] * k[2] * v]]
    e = to_euler(m)
    return e, _mul(parent_world, euler_m(e))


def flat_local(parent_world, yaw_deg):
    """Local angles that lay a paw flat (sole down), turned yaw_deg."""
    e = to_euler(_mul(_t(parent_world), _ry(math.radians(yaw_deg))))
    return e


# Draped over Grim's shoulder like a cat: her body lies down his upper back
# (tipped nose-up by DRAPE degrees against it), her chest at the top of the
# shoulder, and her front legs and head over it. Leg directions are in her
# root's frame, which stays level with Grim (side = +1 for her left, -1 for
# her right).
DRAPE = -78
REST_LEGS = {
    'front': {'upper': (0.22, 0.10, 1.0), 'lower': (0.05, -0.85, 0.55), 'paw_yaw': -90},   # over the shoulder
    'hind': {'upper': (0.40, -0.10, 1.0), 'lower': (0.10, -0.55, 0.85), 'paw_yaw': -60},   # gripping his back
}


def perch(t, period=2.2):
    """Resting draped over his shoulder: body along his back, front paws and
    head over the top, head up beside his, tail hanging down his back in a
    gentle S and swaying."""
    w = 2 * math.pi * t / period
    breathe = math.sin(w)
    p = {}
    p['hara_body'] = (DRAPE + 1.0 * breathe, 0, 0)
    p['hara_pelvis'] = (4, 0, 0)
    # The neck bends forward over the shoulder, bringing her head back level.
    bend = [22, 22, 18, 12, 4]
    for k, b in enumerate(NECK):
        p[b] = (bend[k] - 1.2 * breathe, 4 * math.sin(w + 0.6 - 0.35 * k), 0)
    # An occasional look round, out of step with her breathing.
    glance = 9 * math.sin(w * 0.5 + 1.2) + 4 * math.sin(w * 1.5 + 0.4)
    p['hara_head'] = (2 + 1.0 * breathe, glance, 3 * math.sin(w * 0.5))
    p['hara_jaw'] = (4 + 3 * max(0.0, math.sin(w)), 0, 0)
    for k, b in enumerate(TAIL):
        # Hangs down his back in a gentle S.
        pitch = -14 if k == 0 else (-2 if k < 8 else (6 if k < 16 else -6))
        sway = 6 * math.sin(w - 0.45 * k) * min(1.0, k / 6 + 0.2)
        p[b] = (pitch, sway, 0)
    set_legs(p, REST_LEGS)
    return p


def level(p):
    """The same pose with her body level again (for hopping off him)."""
    q = dict(p)
    q['hara_body'] = (-4, 0, 0)
    for k, b in enumerate(NECK):
        q[b] = ([-22, -10, 0, 8, 10][k], 0, 0)
    q['hara_head'] = (14, 0, 0)
    for k, b in enumerate(TAIL):
        q[b] = (-40 if k == 0 else (-9 if k < 7 else (17 if k < 16 else -12)), 0, 0)
    return q


def set_legs(p, legs):
    """Points each leg's bones along the directions in legs (as REST_LEGS)."""
    body = euler_m(p['hara_body'])
    pelvis = _mul(body, euler_m(p['hara_pelvis']))
    for end, s in LEGS:
        side = 1 if s == 'L' else -1
        spec = legs[end]
        parent = body if end == 'front' else pelvis
        up, lo = spec['upper'], spec['lower']
        e1, w1 = aim_local(parent, (side, 0, 0), (side * up[0], up[1], up[2]))
        e2, w2 = aim_local(w1, (side, 0, 0), (side * lo[0], lo[1], lo[2]))
        p['hara_%s_upper.%s' % (end, s)] = e1
        p['hara_%s_lower.%s' % (end, s)] = e2
        p['hara_%s_paw.%s' % (end, s)] = flat_local(w2, side * spec['paw_yaw'])


def blend(a, b, t):
    return {k: tuple(x + (y - x) * t for x, y in zip(a[k], b.get(k, a[k]))) for k in a}


def adjust(p, changes):
    q = dict(p)
    for k, (dx, dy, dz) in changes.items():
        x, y, z = q[k]
        q[k] = (x + dx, y + dy, z + dz)
    return q


def shoot_pose(stage):
    """stage 'rear': head pulled back to spit; 'spit': head thrust forward,
    jaw wide; 'after': jaw still open, settling."""
    p = perch(0)
    if stage == 'rear':
        return adjust(p, {'hara_body': (-6, 0, 0), 'hara_neck_1': (-18, 0, 0), 'hara_neck_2': (-10, 0, 0),
                          'hara_neck_4': (-8, 0, 0), 'hara_head': (-6, 0, 0), 'hara_jaw': (6, 0, 0),
                          'hara_tail_1': (10, 0, 0), 'hara_tail_2': (6, 0, 0)})
    if stage == 'spit':
        return adjust(p, {'hara_body': (6, 0, 0), 'hara_neck_1': (14, 0, 0), 'hara_neck_2': (8, 0, 0),
                          'hara_neck_4': (6, 0, 0), 'hara_neck_5': (6, 0, 0), 'hara_head': (-10, 0, 0),
                          'hara_jaw': (38, 0, 0), 'hara_tail_1': (-8, 0, 0)})
    return adjust(p, {'hara_neck_1': (6, 0, 0), 'hara_head': (-4, 0, 0), 'hara_jaw': (22, 0, 0)})


TUCKED_LEGS = {   # drawn in, in the air
    'front': {'upper': (0.45, -0.55, 0.45), 'lower': (0.15, 0.25, -1.0), 'paw_yaw': -90},
    'hind': {'upper': (0.40, -0.45, 0.65), 'lower': (0.15, 0.20, -1.0), 'paw_yaw': -60},
}
REACHING_LEGS = {   # stretched down for the landing
    'front': {'upper': (0.35, -0.90, 0.25), 'lower': (0.15, -1.0, 0.15), 'paw_yaw': -90},
    'hind': {'upper': (0.35, -0.90, -0.10), 'lower': (0.15, -1.0, 0.05), 'paw_yaw': -60},
}


def hop_pose(stage):
    """Jumping off Grim's shoulder while he rolls: 'crouch', 'tuck' in the air
    (legs drawn in, tail curled up over her back), 'reach' for the landing."""
    p = level(perch(0))
    if stage == 'crouch':
        return adjust(p, dict({'hara_body': (8, 0, 0), 'hara_neck_1': (14, 0, 0), 'hara_head': (-8, 0, 0)},
                              **{b: (4, 0, 0) for b in TAIL[:6]}))
    if stage == 'tuck':
        q = adjust(p, {'hara_body': (-10, 0, 0), 'hara_neck_1': (10, 0, 0), 'hara_head': (-6, 0, 0)})
        set_legs(q, TUCKED_LEGS)
        for k, b in enumerate(TAIL):
            q[b] = (14 if k < 14 else 6, 0, 0)  # curled up over her back
        return q
    q = adjust(p, {'hara_body': (-4, 0, 0)})
    set_legs(q, REACHING_LEGS)
    return q


def flinch_pose():
    """Grim was hit: she ducks and clings."""
    return adjust(perch(0), {'hara_body': (10, 0, 0), 'hara_neck_1': (22, 0, 0), 'hara_neck_2': (10, 0, 0),
                             'hara_head': (-10, 0, 6), 'hara_jaw': (14, 0, 0),
                             'hara_tail_1': (12, 0, 0), 'hara_tail_2': (8, 0, 0)})


def write_keys(f, t, pose):
    for b in sorted(pose):
        x, y, z = pose[b]
        f.write('rot %.3f %-20s %8.2f %8.2f %8.2f\n' % (t, b, x, y, z))


def main():
    with open(OUT, 'w') as f:
        f.write('# Hara: rig and animations.\n'
                '# Made by tools/hara_anims.py; re-running it overwrites this file, so make\n'
                '# lasting changes in the script. Her model and bones come from Hara.blend\n'
                '# through tools/parts_to_grim.py and tools/hara_parts.txt.\n\n'
                'mesh hara.mesh\ninclude bones.txt\n\n')
        period = 2.2
        f.write('# Sitting on Grim\'s shoulder.\nanim perch %.2f loop\n' % period)
        for i in range(9):
            write_keys(f, period * i / 8, perch(period * i / 8, period))
        f.write('\n# Spitting a fireball. The fireball leaves at 0.10 s (see tuning.txt).\n'
                'anim shoot 0.42 once\n')
        for t, pose in ((0.0, perch(0)), (0.07, shoot_pose('rear')), (0.12, shoot_pose('spit')),
                        (0.22, shoot_pose('after')), (0.42, perch(0))):
            write_keys(f, t, pose)
        f.write('\n# Off his shoulder while he rolls, and back on.\nanim hop 0.5 once\n')
        for t, pose in ((0.0, hop_pose('crouch')), (0.12, hop_pose('tuck')), (0.34, hop_pose('tuck')),
                        (0.44, hop_pose('reach')), (0.5, perch(0))):
            write_keys(f, t, pose)
        f.write('\n# Grim was hit.\nanim flinch 0.4 once\n')
        for t, pose in ((0.0, perch(0)), (0.06, flinch_pose()), (0.2, flinch_pose()), (0.4, perch(0))):
            write_keys(f, t, pose)
    print('wrote', os.path.normpath(OUT))


if __name__ == '__main__':
    main()
