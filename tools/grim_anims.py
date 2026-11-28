"""Writes assets/platformer/grim.txt: Grim's rig (the generated bones, the
joint his scythe hangs on) and his animations.

Poses are described as directions in character space (+x is Grim's left, +y
is up, +z is the way he faces). This script turns them into the rotation keys
the engine plays, using exactly the engine's rotation convention.

    python tools/grim_anims.py

Re-running overwrites grim.txt, so make lasting changes here.
"""
import math
import os
import re

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, '..', 'assets', 'platformer')


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


# ---- Engine rotation convention: euler(x, y, z degrees) = Ry * Rx * Rz.
def rx(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def ry(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rz(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def euler(deg):
    x, y, z = (math.radians(d) for d in deg)
    return ry(y) @ rx(x) @ rz(z)


def to_euler(r):
    x = math.asin(max(-1.0, min(1.0, -r[1, 2])))
    if abs(math.cos(x)) > 1e-6:
        z = math.atan2(r[1, 0], r[1, 1])
        y = math.atan2(r[0, 2], r[2, 2])
    else:  # looking straight up or down: fold z into y
        z = 0.0
        y = math.atan2(-r[2, 0], r[0, 0])
    return np.degrees([x, y, z])


def aim_rotation(a, b):
    """Smallest rotation taking direction a to direction b."""
    a, b = unit(a), unit(b)
    v = np.cross(a, b)
    c = float(np.dot(a, b))
    if c < -0.9999:
        axis = unit(np.cross(a, [1, 0, 0] if abs(a[0]) < 0.9 else [0, 1, 0]))
        return 2 * np.outer(axis, axis) - np.eye(3)
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def frame(p, s):
    """Orthonormal basis whose first axis is p and second is s made perpendicular."""
    p = unit(p)
    s = unit(np.asarray(s, float) - np.dot(s, p) * p)
    return np.column_stack([p, s, np.cross(p, s)])


def orient_rotation(rest_p, rest_s, p, s):
    return frame(p, s) @ frame(rest_p, rest_s).T


# ---- Which scythe Grim carries. Both use the same joint and grip sockets.
SCYTHE_FILE = 'scythes/grim_scythe.txt'      # Grim's Scythe (from Grim_Scythe.blend)
# SCYTHE_FILE = 'scythes/deaths_scythe.txt'  # Death's Scythe (simple shapes)

# Where the scythe joint sits in the right fist: the middle of the grip.
FIST_GRIP_R = np.array([-0.12, -0.075, 0.0])
FIST_GRIP_L = np.array([0.12, -0.075, 0.0])


def read_bones(path):
    out = []
    for line in open(path):
        t = line.split('#')[0].split()
        if t and t[0] == 'bone':
            parent = t[t.index('parent') + 1] if 'parent' in t else None
            out.append((t[1], parent, np.array([float(x) for x in t[2:5]])))
    return out


# ---- The skeleton: Grim's generated bones, the scythe joint, the scythe's bones.
BONES = read_bones(os.path.join(ASSETS, 'grim', 'bones.txt'))
BONES.append(('scythe', 'hand.R', FIST_GRIP_R))
BONES += read_bones(os.path.join(ASSETS, 'scythes', 'grim_scythe_bones.txt'))
PARENT = {n: p for n, p, _ in BONES}
REST = {n: pos for n, _, pos in BONES}

# Rest directions used by aim() and hand(): where each bone points in the T-pose.
LIMB_REST = {
    'upper_arm.R': (-1, 0, 0), 'forearm.R': (-1, 0, 0),
    'upper_arm.L': (1, 0, 0), 'forearm.L': (1, 0, 0),
    'thigh.R': (0, -1, 0), 'shin.R': (0, -1, 0), 'thigh.L': (0, -1, 0), 'shin.L': (0, -1, 0),
    'foot.R': (0, -0.54, 0.84), 'foot.L': (0, -0.54, 0.84),
}
# Hands: thumb side is forward and fingers point outward in the T-pose.
HAND_REST = {'hand.R': ((0, 0, 1), (-1, 0, 0)), 'hand.L': ((0, 0, 1), (1, 0, 0))}
# Dangling pieces on the scythe: the way each hangs, in the scythe's frame.
HANG_REST = {'scythe_pendant_swing': (0, -0.163, 0.075), 'scythe_ribbon_swing': (0, -0.222, -0.09)}


# Pose entries:
#   bone: local((x, y, z))          rotation relative to the parent, in degrees
#   bone: aim(direction)            bone points this way in character space
#   bone: hand(thumb, fingers)      thumb side and finger direction of a hand
#   bone: hang(direction)           a dangling piece hangs this way in character space
#   'offset': {bone: (dx, dy, dz)}  moves a bone away from its rest position
#   'reach_r': (point, thumb, fingers)   right arm reaches so the middle of the
#                                   fist is at point, hand turned that way
#   'grab_l': s                     left fist holds the shaft s metres from the
#                                   primary grip (+ toward the blade, - toward the butt)
#   'regrip': s                     right fist holds the shaft s metres from the
#                                   primary grip (0 is its usual one-handed hold);
#                                   changing s over time slides the hands
#                                   secondary grip (for two-handed swings)
def local(deg): return ('local', deg)
def aim(d): return ('aim', d)
def hand(thumb, fingers): return ('hand', thumb, fingers)
def hang(d): return ('hang', d)
def follow(d): return ('follow', d)  # aim, turning as little as possible from the previous key


REST_ROT = {}  # filled in once scythe_rest() is known
# Which way the elbows point when the arms reach: down and a little out to
# each side, measured in the chest's own frame so the elbows turn with him.
ELBOW = {'R': np.array([-0.45, -1.0, -0.1]), 'L': np.array([0.45, -1.0, -0.1])}


def elbow_pole(side, world):
    return world['torso'] @ ELBOW[side]
MAX_STRETCH = 1.25  # floating limbs may drift apart this much to reach


def two_bone(shoulder, target, a, b, pole):
    """Elbow position for a two-part limb, and the stretch needed to reach."""
    d_vec = target - shoulder
    d = float(np.linalg.norm(d_vec))
    k = 1.0
    if d > (a + b) * 0.985:
        k = min(MAX_STRETCH, d / ((a + b) * 0.985))
    a, b = a * k, b * k
    u = d_vec / d
    cos_a = max(-1.0, min(1.0, (a * a + d * d - b * b) / (2 * a * d)))
    v = pole - np.dot(pole, u) * u
    v = v / np.linalg.norm(v)
    elbow = shoulder + a * (cos_a * u + math.sqrt(max(0.0, 1 - cos_a * cos_a)) * v)
    return elbow, k


def solve(pose):
    """Returns ({bone: local euler degrees}, {bone: position}) for every bone."""
    pose = dict(pose)
    positions = {}
    rest_pos = dict(REST)
    for b_, off in pose.get('offset', {}).items():
        rest_pos[b_] = REST[b_] + np.array(off)
    if 'regrip' in pose:
        # Right fist further along the shaft: shift the scythe so that point of
        # the shaft lands in his fist.
        rest_pos['scythe'] = FIST_GRIP_R - REST_ROT['scythe'] @ np.array([0.0, float(pose['regrip']), 0.0])
    for side, plant in (pose.get('plant') or {}).items():
        # Keep a foot planted: bend the leg so the ankle lands on the target.
        world, pos = forward(pose, rest_pos)
        hip = pos['thigh.' + side]
        a = np.linalg.norm(REST['shin.' + side])
        b = np.linalg.norm(REST['foot.' + side])
        ankle, toe_yaw = np.asarray(plant[0], float), plant[1]
        knee_pole = np.array([0.25 if side == 'L' else -0.25, 0.0, 1.0])
        knee, k = two_bone(hip, ankle, a, b, knee_pole)
        pose['thigh.' + side] = follow(knee - hip)
        pose['shin.' + side] = follow(ankle - knee)
        pose['foot.' + side] = aim(ry(math.radians(toe_yaw)) @ np.array(LIMB_REST['foot.' + side], float))
        if k > 1.0:
            rest_pos['shin.' + side] = REST['shin.' + side] * k
            rest_pos['foot.' + side] = REST['foot.' + side] * k
            positions['stretch.leg' + side] = k
    for side, reach in (('R', pose.get('reach_r')), ('L', pose.get('reach_l'))):
        if reach is None:
            continue
        point, thumb, fingers = reach
        hand_name = 'hand.' + side
        rp, rs = HAND_REST[hand_name]
        w_hand = orient_rotation(rp, rs, thumb, fingers)
        fist = FIST_GRIP_R if side == 'R' else FIST_GRIP_L
        target = np.asarray(point, float) - w_hand @ fist
        world, pos = forward(pose, rest_pos)
        shoulder = pos['upper_arm.' + side]
        a = np.linalg.norm(REST['forearm.' + side])
        b = np.linalg.norm(REST[hand_name])
        elbow, k = two_bone(shoulder, target, a, b, elbow_pole(side, world))
        pose['upper_arm.' + side] = follow(elbow - shoulder)
        pose['forearm.' + side] = follow(target - elbow)
        pose[hand_name] = hand(thumb, fingers)
        if k > 1.0:
            rest_pos['forearm.' + side] = REST['forearm.' + side] * k
            rest_pos[hand_name] = REST[hand_name] * k
        positions['stretch.' + side] = k
    if pose.get('grab_l') is not None and pose.get('grab_l') is not False:
        world, pos = forward(pose, rest_pos)
        ws = world['scythe']
        grip = pos['scythe'] + ws @ np.array([0.0, float(pose['grab_l']), 0.0])
        pose['reach_l'] = (grip, ws @ np.array([0, 1, 0]), ws @ np.array([0, 0, 1]))
        pose['grab_l'] = False
        pose['offset'] = {}
        angles, pos2 = solve_with(pose, rest_pos)
        return angles, pos2, positions
    angles, pos = solve_with(pose, rest_pos)
    return angles, pos, positions


def solve_with(pose, rest_pos):
    if pose.get('reach_l') is not None:
        point, thumb, fingers = pose['reach_l']
        rp, rs = HAND_REST['hand.L']
        w_hand = orient_rotation(rp, rs, thumb, fingers)
        target = np.asarray(point, float) - w_hand @ FIST_GRIP_L
        world, pos = forward(pose, rest_pos)
        shoulder = pos['upper_arm.L']
        a = np.linalg.norm(REST['forearm.L'])
        b = np.linalg.norm(REST['hand.L'])
        elbow, k = two_bone(shoulder, target, a, b, elbow_pole('L', world))
        pose = dict(pose)
        pose['upper_arm.L'] = follow(elbow - shoulder)
        pose['forearm.L'] = follow(target - elbow)
        pose['hand.L'] = hand(thumb, fingers)
        rest_pos = dict(rest_pos)
        if k > 1.0:
            rest_pos['forearm.L'] = REST['forearm.L'] * k
            rest_pos['hand.L'] = REST['hand.L'] * k
        STRETCH_L[0] = k
    world, pos, angles = forward(pose, rest_pos, want_angles=True)
    LAST_WORLD.clear()
    LAST_WORLD.update(world)
    return angles, {b_: rest_pos[b_] for b_ in rest_pos}


STRETCH_L = [1.0]
PREV_WORLD = {}   # bone orientations at the previous key, for follow()
LAST_WORLD = {}   # bone orientations from the latest solve


def solve_sequence(keys):
    """Solves an animation's keys in order, each follow() turning from the last."""
    PREV_WORLD.clear()
    out = []
    for t, p in keys:
        angles, pos, info = solve(p)
        PREV_WORLD.clear()
        PREV_WORLD.update(LAST_WORLD)
        out.append((t, angles, pos, info))
    PREV_WORLD.clear()
    return out


def fk_point(bone, base):
    """Rest position of a bone relative to an ancestor 'base', in base's frame."""
    p = np.zeros(3)
    b_ = bone
    while b_ != base:
        p = p + REST[b_]  # rest frames below the scythe joint are not rotated
        b_ = PARENT[b_]
    return p


def forward(pose, rest_pos, want_angles=False):
    world, pos, angles = {}, {}, {}
    for name, parent, _ in BONES:
        pw = world[parent] if parent else np.eye(3)
        pp = pos[parent] if parent else np.zeros(3)
        rest_rot = REST_ROT.get(name, np.eye(3))
        spec = pose.get(name)
        if spec is None:
            loc = rest_rot
        elif spec[0] == 'local':
            loc = euler(spec[1])
        elif spec[0] == 'aim':
            loc = pw.T @ aim_rotation(LIMB_REST[name], spec[1])
        elif spec[0] == 'hand':
            rp, rs = HAND_REST[name]
            loc = pw.T @ orient_rotation(rp, rs, spec[1], spec[2])
        elif spec[0] == 'world':
            loc = pw.T @ spec[1]          # a fixed orientation in character space
        elif spec[0] == 'follow':
            # Aim the bone with the smallest turn from where it was in the
            # previous key, so it never spins round its own length between keys.
            prev = PREV_WORLD.get(name)
            if prev is None:
                loc = pw.T @ aim_rotation(LIMB_REST[name], spec[1])
            else:
                loc = pw.T @ aim_rotation(prev @ np.array(LIMB_REST[name], float), spec[1]) @ prev
        elif spec[0] == 'hang':
            now = pw @ rest_rot @ np.array(HANG_REST[name], float)
            loc = pw.T @ aim_rotation(now, spec[1]) @ pw @ rest_rot
        world[name] = pw @ loc
        pos[name] = pp + pw @ rest_pos[name]
        angles[name] = to_euler(loc)
    if want_angles:
        return world, pos, angles
    return world, pos


def near(a, prev):
    """Picks the equivalent angles closest to the previous key, so blends take
    the short way. Every rotation has two sets of angles in this order,
    (x, y, z) and (180 - x, y + 180, z + 180); try both, wrapped by 360s."""
    if prev is None:
        return a
    best = None
    for cand in (np.asarray(a, float), np.array([180 - a[0], a[1] + 180, a[2] + 180])):
        c = np.array([x + 360 * round((p - x) / 360) for x, p in zip(cand, prev)])
        d = float(np.sum((c - prev) ** 2))
        if best is None or d < best[0]:
            best = (d, c)
    return best[1]


FIST_R = {f + '.R': local((0, 0, 160)) for f in ('finger_1', 'finger_2', 'finger_3', 'finger_4')}
FIST_R['thumb.R'] = local((0, -40, 100))
FIST_L = {f + '.L': local((0, 0, -160)) for f in ('finger_1', 'finger_2', 'finger_3', 'finger_4')}
FIST_L['thumb.L'] = local((0, 40, -100))
RELAXED_L = {f + '.L': local((0, 0, -30)) for f in ('finger_1', 'finger_2', 'finger_3', 'finger_4')}
RELAXED_L['thumb.L'] = local((-20, 0, -15))


def with_hands(pose, left=RELAXED_L):
    p = dict(FIST_R)
    p.update(left)
    p.update(pose)
    return p


def scythe_rest_matrix():
    # Scythe +y (shaft) lies along the thumb side of the fist, and scythe +z
    # (blade) along the fingers, using the right hand's rest directions.
    thumb, fingers = HAND_REST['hand.R']
    r = np.column_stack([np.cross(thumb, fingers), thumb, fingers])
    # columns: where scythe x, y, z go. Check it is a proper rotation.
    assert abs(np.linalg.det(r) - 1) < 1e-6
    return r


def scythe_rest():
    return to_euler(scythe_rest_matrix())


REST_ROT['scythe'] = scythe_rest_matrix()


# ---- Animations: (name, duration, loop, [(time, pose), ...])
def sweep(theta_deg, height=-0.28):
    """Radial direction around Grim at angle theta (0 = straight ahead, + to his left)."""
    t = math.radians(theta_deg)
    return np.array([math.sin(t), height, math.cos(t)])


def tangent(theta_deg):
    t = math.radians(theta_deg)
    r = np.array([math.sin(t), 0, math.cos(t)])
    return np.array([r[2], 0, -r[0]])  # direction of a right-to-left sweep


# Where the feet stand during the swing: a wide stance, left foot forward, as a
# mower stands. (ankle position, toe turn in degrees; + turns toes to his left)
SWING_FEET = {'R': ((-0.28, 0.24, -0.14), -25), 'L': ((0.26, 0.24, 0.20), 12)}


def shaft_dir(theta, pitch):
    """Shaft direction for an azimuth (0 = ahead, + to Grim's left) and a pitch
    (degrees above level; past 90 it points back over his head)."""
    t, p = math.radians(theta), math.radians(pitch)
    return np.array([math.sin(t) * math.cos(p), math.sin(p), math.cos(t) * math.cos(p)])


def swing_pose(theta, grip, torso_twist, lean=0.0, crouch=0.0, pitch=0.0, shift=0.0, turn=0.0, blade=None,
               hands=(0.0, 0.62)):
    """A two-handed attack pose. theta, pitch: which way the shaft points (see
    shaft_dir). grip: where the right fist is (on the secondary grip). crouch:
    how far the hips drop. shift: weight moving sideways (+ onto his left foot).
    turn: the whole body turned this many degrees to his left (for spins); theta,
    grip and the feet are given before the turn. blade: which way the blade faces.
    hands: where the left and right fists hold the shaft, in metres from the
    primary grip (+ toward the blade). The feet stay planted."""
    rot = ry(math.radians(turn))
    shaft = shaft_dir(theta + turn, pitch)
    if blade is None:
        blade = tangent(theta + turn)
    feet = {side: (rot @ np.array(pos, float), yaw + turn) for side, (pos, yaw) in SWING_FEET.items()}
    return with_hands({
        'hips': local((0, turn + torso_twist * 0.35, 0)),
        'torso': local((lean, torso_twist * 0.65, 0)),
        'head_float': local((-lean * 0.4, -torso_twist * 0.3, 0)),
        'regrip': float(hands[1]),
        'reach_r': (rot @ np.array(grip, float), shaft, blade),
        'grab_l': float(hands[0]),
        'plant': feet,
        # The charm and ribbon trail behind the blade's motion.
        'scythe_pendant_swing': hang(np.array([0, -1, 0]) - 1.2 * blade),
        'scythe_ribbon_swing': hang(np.array([0, -1, 0]) - 1.5 * blade),
        'offset': {'hips': tuple(rot @ np.array([shift, 0, 0]) + np.array([0, -crouch, 0]))},
    }, left=FIST_L)


IDLE_ARM_R = {
    'upper_arm.R': aim((-0.28, -1, 0.05)),
    'forearm.R': aim((-0.05, -0.2, 1)),
    'hand.R': hand((0.0, 1, 0.12), (0, 0, 1)),
}


def idle(breath, sway=0.0, look=0.0):
    """breath 0..1 (chest up at 1); sway -1..1, a slow weight shift side to
    side (his upper body leans with it, his head turns slightly against it);
    look -1..1, his head glancing round. Layered at different rhythms (see
    IDLE below) so the loop never looks like two poses rocking."""
    p = with_hands({
        'hips': local((0, 0, -1.6 * sway)),
        'torso': local((2 + 2 * breath, 2.5 * sway, 2.0 * sway)),
        'head_float': local((-3 * breath + 1.5 * look * look, 7 * look - 2 * sway, -1.5 * sway)),
        'upper_arm.L': aim((0.3 + 0.03 * sway, -1, 0.02 * breath)),
        'forearm.L': aim((0.15, -1, 0.25 + 0.04 * breath)),
        'hand.L': hand((0.0, 0, 1), (0.08, -1, 0.15)),
        'thigh.R': aim((-0.08 - 0.02 * sway, -1, 0.0)), 'thigh.L': aim((0.08 - 0.02 * sway, -1, 0.0)),
        'offset': {'hips': (0.012 * sway, -0.015 * breath, 0), 'head_float': (0, 0.012 * breath, 0)},
        'scythe_pendant_swing': hang((0.08 * breath - 0.04 - 0.05 * sway, -1, 0.05)),
        'scythe_ribbon_swing': hang((0.06 - 0.12 * breath - 0.04 * sway, -1, -0.05)),
    })
    p.update(IDLE_ARM_R)
    return p


def idle_at(u):
    """u 0..1 round the idle loop: two breaths, one weight shift, one glance."""
    w = 2 * math.pi * u
    breath = 0.5 - 0.5 * math.cos(2 * w)
    sway = math.sin(w)
    look = math.sin(w + 1.1) * 0.6 + 0.25 * math.sin(3 * w)
    return idle(breath, sway, look)


IDLE_TIME = 3.6
IDLE = [(IDLE_TIME * k / 12, idle_at(k / 12)) for k in range(12)]


def run(phase):
    """phase 0..1. Right leg forward at 0, left leg forward at 0.5."""
    s = math.sin(2 * math.pi * phase)
    c = math.cos(2 * math.pi * phase)
    lift_r = max(0.0, -c)   # right foot off the ground while swinging forward
    lift_l = max(0.0, c)
    return with_hands({
        'hips': local((0, -8 * s, 0)),
        'torso': local((12, 12 * s, 0)),
        'head_float': local((-8, -6 * s, 0)),
        'thigh.R': aim((0, -1, 0.75 * s + 0.1)),
        'shin.R': aim((0, -1, 0.35 * s - 0.9 * lift_r)),
        'thigh.L': aim((0, -1, -0.75 * s + 0.1)),
        'shin.L': aim((0, -1, -0.35 * s - 0.9 * lift_l)),
        # Feet flat while on the ground, toes dropping as each foot lifts.
        'foot.R': aim((0, -0.54 - 0.4 * lift_r, 0.84)),
        'foot.L': aim((0, -0.54 - 0.4 * lift_l, 0.84)),
        'upper_arm.L': aim((0.28, -1, 0.55 * s)),
        'forearm.L': aim((0.1, -0.35, 0.9 + 0.3 * s)),
        'hand.L': hand((0, 0.6, 0.6), (0, -0.4, 1)),
        # The scythe trails behind and to the side, blade up.
        'upper_arm.R': aim((-0.45, -1, -0.25 - 0.2 * s)),
        'forearm.R': aim((-0.35, -0.7, -0.45 - 0.15 * s)),
        'hand.R': hand((-0.15, 0.55, -1), (0.1, 1, 0.2)),
        'scythe_pendant_swing': hang((0.15 * s, -1, -0.5 - 0.2 * abs(c))),
        'scythe_ribbon_swing': hang((-0.2 * s, -0.8, -0.9 - 0.3 * abs(c))),
        'offset': {'hips': (0, 0.04 * abs(c) - 0.01, 0)},
    }, left=FIST_L)


JUMP = with_hands({
    'torso': local((-6, 0, 0)),
    'head_float': local((-6, 0, 0)),
    'thigh.R': aim((-0.1, -0.35, 1)), 'shin.R': aim((0, -1, -0.15)),
    'thigh.L': aim((0.1, -0.9, 0.2)), 'shin.L': aim((0, -0.5, -1)),
    'upper_arm.L': aim((1, 0.6, 0.1)), 'forearm.L': aim((0.7, 1, 0.2)),
    'hand.L': hand((0, 0, 1), (0.3, 1, 0)),
    'upper_arm.R': aim((-1, 0.5, 0.1)), 'forearm.R': aim((-0.6, 1, 0.3)),
    'hand.R': hand((-0.2, 1, 0.3), (-0.7, 0, 0.7)),
    'scythe_pendant_swing': hang((0, -1, 0)), 'scythe_ribbon_swing': hang((0, -1, 0.1)),
}, left=FIST_L)

FALL = with_hands({
    'torso': local((8, 0, 0)),
    'head_float': local((6, 0, 0)),
    'thigh.R': aim((-0.12, -1, 0.15)), 'shin.R': aim((-0.05, -1, -0.1)),
    'thigh.L': aim((0.12, -1, -0.05)), 'shin.L': aim((0.05, -1, -0.25)),
    'upper_arm.L': aim((1, 0.35, -0.1)), 'forearm.L': aim((1, 0.6, 0.1)),
    'hand.L': hand((0, 0, 1), (1, 0.3, 0)),
    'upper_arm.R': aim((-1, 0.2, 0.0)), 'forearm.R': aim((-0.8, 0.5, 0.35)),
    'hand.R': hand((-0.3, 1, 0.2), (-0.4, -0.1, 1)),
    'scythe_pendant_swing': hang((0, 1, 0.3)), 'scythe_ribbon_swing': hang((0, 1, -0.2)),
}, left=RELAXED_L)

# Grim's attacks, as a few designed moments each. All are two-handed: his right
# fist on the scythe's secondary grip, his left on the primary, feet planted.
# Each attack starts where the one before it in a combo ends, so combos flow:
#   light_1 > light_2 > light_3      forehand, backhand, spinning sweep
#   light_1 > light_2 > light_heavy  ...then a rising launcher
#   heavy_1 > heavy_2                the great descending arc, then up and over into a chop
# heavy_1 follows the owner's references: Death in Metropolis (scythe raised
# over the right shoulder, a great descending arc ending low on the left) and
# real mowing (wide planted stance, the turn from the hips, weight right to left).
#
# Row: time, shaft azimuth, shaft pitch (degrees; see shaft_dir), right fist
# (x, y, z), torso twist, lean, crouch, weight shift[, whole-body turn].
# The blade always faces the way it moves, so every attack cuts with its edge.
# strike: before this time (a wind-up moving the other way) the blade already
# faces the way it will cut.
# hands: (time, left, right) where each fist holds the shaft, in metres from
# the primary grip (+ toward the blade, the butt is at -0.73). The hands slide
# between these: apart for power in wind-ups, the top hand sliding down to
# the bottom one through the strike (as with an axe), back up for control.
# after/settle: the attack that leads into this one in a combo; over the first
# 'settle' seconds Grim turns the scythe in his hands from where that attack
# left the blade to where this one needs it (a twirl, for a change of direction).
ATTACKS = {
    'light_1': dict(time=0.36, lead=1, hands=[(0.00, 0.00, 0.62), (0.08, -0.05, 0.50), (0.17, -0.15, 0.18), (0.26, -0.15, 0.20), (0.36, -0.05, 0.50)], rows=[
        (0.000, -120, 1, (-0.45, 1.53, 0.06), -55, 0, 0.41, -0.04),
        (0.040, -107, 23, (-0.56, 1.44, 0.49), -6, 2, 0.34, -0.03),
        (0.100, -75, 41, (-0.60, 1.11, 0.54), -18, 6, 0.18, -0.02),
        (0.170, 0, -6, (-0.16, 1.07, 0.70), 6, 10, 0.13, 0.00),
        (0.240, 70, -9, (0.24, 1.05, 0.43), 28, 8, 0.16, 0.02),
        (0.360, 105, 11, (0.42, 1.23, 0.13), 53, 4, 0.22, 0.04),
    ]),
    'light_2': dict(time=0.36, lead=1, after='light_1', settle=0.09, twirl='under', hands=[(0.00, -0.05, 0.50), (0.08, -0.10, 0.38), (0.17, -0.15, 0.18), (0.26, -0.15, 0.20), (0.36, -0.05, 0.50)], rows=[
        (0.000, 105, 11, (0.42, 1.23, 0.13), 53, 4, 0.22, 0.04),
        (0.045, 93, 6, (0.40, 1.15, 0.28), 38, 5, 0.20, 0.04),
        (0.080, 75, 10, (0.32, 1.02, 0.41), 17, 6, 0.12, 0.03),
        (0.170, 0, 18, (-0.15, 0.98, 0.61), 0, 10, 0.14, 0.00),
        (0.250, -70, 28, (-0.50, 0.98, 0.42), -39, 8, 0.16, -0.02),
        (0.360, -110, 14, (-0.60, 1.14, 0.30), -38, 4, 0.18, -0.04),
    ]),
    'light_3': dict(time=0.56, lead=1, after='light_2', settle=0.10, hands=[(0.00, -0.05, 0.50), (0.12, -0.30, 0.05), (0.44, -0.30, 0.05), (0.56, -0.05, 0.50)], rows=[
        (0.000, -110, 14, (-0.60, 1.14, 0.30), -38, 4, 0.18, -0.04, 0),
        (0.100, -40, -17, (-0.41, 1.12, 0.59), -19, 10, 0.25, -0.02, 0),
        (0.200, 20, -6, (-0.12, 1.00, 0.55), 5, 12, 0.18, 0.00, 120),
        (0.300, 20, -6, (-0.12, 1.00, 0.55), 5, 12, 0.18, 0.00, 240),
        (0.400, 40, -6, (0.11, 1.02, 0.60), 23, 12, 0.19, 0.02, 340),
        (0.480, 90, -2, (0.36, 1.12, 0.27), 30, 8, 0.28, 0.04, 360),
        (0.560, 110, 10, (0.41, 1.17, 0.03), 52, 4, 0.28, 0.04, 360),
    ]),
    'light_heavy': dict(time=0.56, lead=1, strike=0.15, after='light_2', settle=0.12, hands=[(0.00, -0.05, 0.50), (0.12, 0.00, 0.62), (0.27, -0.10, 0.30), (0.45, 0.00, 0.55), (0.56, 0.00, 0.55)], rows=[
        (0.000, -110, 14, (-0.60, 1.14, 0.30), -38, 4, 0.18, -0.04),
        (0.070, -106, -36, (-0.79, 0.99, 0.30), -49, 13, 0.52, -0.05),
        (0.120, -95, -44, (-0.81, 0.77, 0.32), -47, 18, 0.56, -0.06),
        (0.200, -30, -31, (-0.42, 0.95, 0.65), -13, 16, 0.31, -0.02),
        (0.270, 20, 7, (-0.07, 1.19, 0.61), 6, 6, 0.28, 0.02),
        (0.340, 55, 46, (0.13, 1.64, 0.32), 33, -6, 0.14, 0.04),
        (0.450, 70, 51, (0.15, 1.73, 0.22), 36, -10, 0.10, 0.04),
        (0.560, 70, 57, (0.04, 1.70, 0.21), 29, -6, 0.18, 0.03),
    ]),
    'heavy_1': dict(time=0.60, lead=1, strike=0.15, hands=[(0.00, 0.00, 0.62), (0.125, 0.00, 0.62), (0.30, -0.25, 0.15), (0.45, -0.25, 0.10), (0.60, -0.15, 0.35)], rows=[
        (0.000, -150, 46, (-0.33, 1.59, 0.20), -40, -6, 0.16, -0.05),
        (0.125, -160, 53, (-0.30, 1.63, 0.19), -52, -10, 0.25, -0.07),
        (0.225, -95, 11, (-0.45, 1.57, 0.20), -40, 0, 0.27, -0.04),
        (0.300, -25, -26, (-0.31, 1.19, 0.59), -16, 12, 0.19, 0.00),
        (0.363, 30, -24, (-0.14, 0.74, 0.48), -24, 18, 0.45, 0.04),
        (0.450, 85, -36, (0.36, 0.93, 0.39), 31, 18, 0.27, 0.06),
        (0.600, 120, -39, (0.51, 0.83, 0.09), 60, 12, 0.29, 0.06),
    ]),
    'heavy_2': dict(time=0.66, lead=1, after='heavy_1', settle=0.15, hands=[(0.00, -0.15, 0.35), (0.12, -0.05, 0.55), (0.32, 0.00, 0.62), (0.46, -0.12, 0.18), (0.66, -0.12, 0.22)], rows=[
        (0.000, 120, -39, (0.51, 0.83, 0.09), 60, 12, 0.29, 0.06),
        (0.075, 117, -7, (0.48, 1.16, 0.03), 59, 5, 0.25, 0.04),
        (0.120, 110, 18, (0.43, 1.30, 0.07), 60, 0, 0.19, 0.03),
        (0.220, 60, 96, (0.06, 1.69, 0.23), 20, -8, 0.08, 0.01),
        (0.320, 0, 124, (-0.16, 1.85, 0.02), 5, -14, 0.13, 0.00),
        (0.400, 0, 34, (-0.26, 1.64, 0.38), -9, 6, 0.18, 0.00),
        (0.460, 0, -11, (-0.01, 1.16, 0.71), 14, 20, 0.32, 0.00),
        (0.560, 0, -11, (-0.08, 1.14, 0.66), 5, 18, 0.40, 0.00),
        (0.660, 0, -22, (-0.18, 1.21, 0.65), -2, 16, 0.28, 0.00),
    ]),
}
ATTACK_STEP = 0.015


_KEY_CACHE = {}


def rotate_about(v, axis, angle):
    axis = axis / np.linalg.norm(axis)
    return v * math.cos(angle) + np.cross(axis, v) * math.sin(angle) + axis * np.dot(axis, v) * (1 - math.cos(angle))


def attack_keys(name):
    if name in _KEY_CACHE:
        return _KEY_CACHE[name]
    spec = ATTACKS[name]
    rows = spec['rows']
    rows = [(r[0], np.array([r[1], r[2], *r[3], r[4], r[5], r[6], r[7], r[8] if len(r) > 8 else 0.0], float))
            for r in rows]
    # columns of v: theta, pitch, gx, gy, gz, twist, lean, crouch, shift, turn

    def at(t):
        # Catmull-Rom through the rows: smooth, and passes through each one.
        i = max(k for k in range(len(rows) - 1) if rows[k][0] <= t + 1e-9) if t < rows[-1][0] else len(rows) - 2
        t0, t1 = rows[i][0], rows[i + 1][0]
        u = (t - t0) / (t1 - t0)
        p1, p2 = rows[i][1], rows[i + 1][1]
        p0 = rows[i - 1][1] if i > 0 else p1
        p3 = rows[i + 2][1] if i + 2 < len(rows) else p2
        return 0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u
                      + (-p0 + 3 * p1 - 3 * p2 + p3) * u ** 3)

    end = rows[-1][0]
    n = int(round(end / ATTACK_STEP))
    times = [end * k / n for k in range(n + 1)]
    vals = [at(t) for t in times]
    shafts = [shaft_dir(v[0] + v[9], v[1]) for v in vals]
    # The blade faces the way the shaft is moving (or trails it, for lead -1).
    blades = [None] * len(times)
    for k in range(len(times)):
        a, b = max(0, k - 2), min(len(times) - 1, k + 2)
        m = shafts[b] - shafts[a]
        m = m - np.dot(m, shafts[k]) * shafts[k]
        if np.linalg.norm(m) > 0.12:   # only trust clearly moving moments
            blades[k] = spec['lead'] * m / np.linalg.norm(m)
    if 'strike' in spec:
        ks = min(range(len(times)), key=lambda k: abs(times[k] - spec['strike']))
        ks = next(k for k in range(ks, len(times)) if blades[k] is not None)
        for k in range(ks):
            blades[k] = blades[ks]
    known = [k for k in range(len(times)) if blades[k] is not None]
    for k in range(len(times)):  # holds: keep the nearest moving blade direction
        if blades[k] is None:
            nearest = min(known, key=lambda j: abs(j - k))
            blades[k] = blades[nearest]
    # smooth a little so the hands never jitter
    smooth = []
    for k in range(len(times)):
        acc = sum(blades[j] for j in range(max(0, k - 2), min(len(times), k + 3)))
        acc = acc - np.dot(acc, shafts[k]) * shafts[k]
        smooth.append(acc / np.linalg.norm(acc))
    # Never let the blade (and so the hands) swing round faster than 30 degrees
    # a key: when the scythe nearly stops, its direction of motion is noisy.
    for k in range(1, len(smooth)):
        d = shafts[k]
        prev = smooth[k - 1] - np.dot(smooth[k - 1], d) * d
        prev = prev / np.linalg.norm(prev)
        ang = math.atan2(np.dot(np.cross(prev, smooth[k]), d), np.dot(prev, smooth[k]))
        lim = math.radians(30)
        smooth[k] = rotate_about(prev, d, max(-lim, min(lim, ang)))
    if 'after' in spec:
        # Start from the blade where the lead-in attack left it, and turn it
        # round the shaft to this attack's blade by the end of 'settle'.
        entry = attack_keys(spec['after'])[-1][1]['reach_r'][2]
        up = np.array([0.0, 1.0, 0.0])
        prev_angle = None
        for k, t in enumerate(times):
            if t >= spec['settle']:
                break
            d = shafts[k]
            e = entry - np.dot(entry, d) * d
            e = e / np.linalg.norm(e)
            b = smooth[k]
            angle = math.atan2(np.dot(np.cross(e, b), d), np.dot(e, b))
            if prev_angle is None:
                if abs(abs(angle) - math.pi) < 0.6:
                    # A half turn: twirl it over the top (or under, if the
                    # attack asks for twirl='under').
                    mid = rotate_about(e, d, math.copysign(math.pi / 2, angle))
                    alt = rotate_about(e, d, -math.copysign(math.pi / 2, angle))
                    over = np.dot(alt, up) > np.dot(mid, up)
                    if over != (spec.get('twirl') == 'under'):
                        angle = angle - math.copysign(2 * math.pi, angle)
            else:
                angle = angle + 2 * math.pi * round((prev_angle - angle) / (2 * math.pi))
            prev_angle = angle
            u = t / spec['settle']
            u = u * u * (3 - 2 * u)
            smooth[k] = rotate_about(e, d, angle * u)
    hand_rows = spec.get('hands', [(0.0, 0.0, 0.62)])

    def hands_at(t):
        # Smoothly ease between the hand positions.
        if t <= hand_rows[0][0]:
            return hand_rows[0][1:]
        for (t0, l0, r0), (t1, l1, r1) in zip(hand_rows, hand_rows[1:]):
            if t <= t1:
                u = (t - t0) / (t1 - t0)
                u = u * u * (3 - 2 * u)
                return (l0 + (l1 - l0) * u, r0 + (r1 - r0) * u)
        return hand_rows[-1][1:]

    keys = []
    for t, v, bl in zip(times, vals, smooth):
        keys.append((round(t, 4), swing_pose(v[0], tuple(v[2:5]), v[5], lean=v[6], crouch=v[7], pitch=v[1],
                                             shift=v[8], turn=v[9], blade=bl, hands=hands_at(t))))
    _KEY_CACHE[name] = keys
    return keys


# ---- Jumping, landing, being hurt and the dodge roll.
def as_local(pose):
    """Solves a still pose and returns it as joint angles relative to each
    parent, so it can ride on a rotating hips bone (the roll)."""
    PREV_WORLD.clear()
    angles, pos, _ = solve(pose)
    out = {b: local(tuple(angles[b])) for b, _, _ in BONES
           if np.max(np.abs(angles[b] - to_euler(REST_ROT.get(b, np.eye(3))))) > 0.01}
    out['offset'] = {b: tuple(pos[b] - REST[b]) for b in pos if np.max(np.abs(pos[b] - REST[b])) > 1e-4}
    return out


STANCE_FEET = {'R': ((-0.16, 0.24, 0.0), -8), 'L': ((0.16, 0.24, 0.02), 8)}
SCYTHE_UP_R = {  # the scythe held upright at his side, as in idle
    'upper_arm.R': aim((-0.3, -1, 0.05)),
    'forearm.R': aim((-0.05, -0.25, 1)),
    'hand.R': hand((0.0, 1, 0.12), (0, 0, 1)),
}


def jump_pose(stage):
    """0 = pushing off, 1 = rising, 2 = knees tucked at the top."""
    legs = [
        {'thigh.R': aim((-0.05, -1, -0.25)), 'shin.R': aim((0, -1, 0.05)), 'foot.R': aim((0, -0.9, 0.45)),
         'thigh.L': aim((0.05, -1, -0.15)), 'shin.L': aim((0, -1, 0.0)), 'foot.L': aim((0, -0.9, 0.45))},
        {'thigh.R': aim((-0.1, -1, -0.1)), 'shin.R': aim((0, -1, -0.15)), 'foot.R': aim((0, -0.8, 0.6)),
         'thigh.L': aim((0.1, -1, 0.05)), 'shin.L': aim((0, -1, -0.1)), 'foot.L': aim((0, -0.8, 0.6))},
        {'thigh.R': aim((-0.15, -0.25, 1)), 'shin.R': aim((0, -1, -0.2)),
         'thigh.L': aim((0.15, -0.45, 1)), 'shin.L': aim((0, -1, -0.35))},
    ][stage]
    arms = [
        {'upper_arm.L': aim((0.4, 0.2, 0.9)), 'forearm.L': aim((0.2, 0.8, 0.6)), 'hand.L': hand((0, 0.3, 1), (0.1, 1, 0.1)),
         'upper_arm.R': aim((-0.55, 0.3, 0.4)), 'forearm.R': aim((-0.3, 0.9, 0.3)), 'hand.R': hand((-0.15, 1, 0.25), (-0.6, 0.1, 0.8))},
        {'upper_arm.L': aim((0.6, 0.7, 0.4)), 'forearm.L': aim((0.4, 1, 0.2)), 'hand.L': hand((0, 0, 1), (0.3, 1, 0)),
         'upper_arm.R': aim((-0.8, 0.6, 0.2)), 'forearm.R': aim((-0.5, 1, 0.3)), 'hand.R': hand((-0.2, 1, 0.3), (-0.7, 0, 0.7))},
        {'upper_arm.L': aim((1, 0.35, 0.15)), 'forearm.L': aim((0.8, 0.6, 0.3)), 'hand.L': hand((0, 0, 1), (1, 0.3, 0)),
         'upper_arm.R': aim((-1, 0.4, 0.15)), 'forearm.R': aim((-0.6, 0.8, 0.4)), 'hand.R': hand((-0.2, 1, 0.3), (-0.6, -0.1, 0.8))},
    ][stage]
    lean = [-5, -8, 8][stage]
    p = {'torso': local((lean, 0, 0)), 'head_float': local((-lean * 0.6, 0, 0))}
    p.update(legs)
    p.update(arms)
    return with_hands(p, left=FIST_L if stage < 2 else RELAXED_L)


def fall_pose(phase):
    """Dangling, arms out for balance, legs reaching for the ground."""
    s = math.sin(2 * math.pi * phase)
    return with_hands({
        'torso': local((6, 3 * s, 0)), 'head_float': local((4, 0, 0)),
        'thigh.R': aim((-0.12, -1, 0.2 + 0.12 * s)), 'shin.R': aim((-0.05, -1, -0.1)),
        'thigh.L': aim((0.12, -1, 0.05 - 0.12 * s)), 'shin.L': aim((0.05, -1, -0.25)),
        'upper_arm.L': aim((1, 0.35 + 0.15 * s, -0.1)), 'forearm.L': aim((1, 0.6 + 0.2 * s, 0.1)),
        'hand.L': hand((0, 0, 1), (1, 0.3, 0)),
        'upper_arm.R': aim((-1, 0.25 - 0.15 * s, 0.0)), 'forearm.R': aim((-0.8, 0.5, 0.35)),
        'hand.R': hand((-0.3, 1, 0.2), (-0.4, -0.1, 1)),
        'scythe_pendant_swing': hang((0, 1, 0.3)), 'scythe_ribbon_swing': hang((0.1 * s, 1, -0.2)),
    }, left=RELAXED_L)


def land_pose(squash):
    """Feet planted, knees giving under the landing."""
    p = with_hands({
        'torso': local((22 * squash, 0, 0)), 'head_float': local((-10 * squash, 0, 0)),
        'upper_arm.L': aim((0.4, -1, 0.35 * squash)), 'forearm.L': aim((0.2, -0.6, 0.8 * squash + 0.2)),
        'hand.L': hand((0, 0, 1), (0.1, -1, 0.3)),
        'plant': STANCE_FEET,
        'offset': {'hips': (0, -0.2 * squash, 0.02 * squash)},
        'scythe_pendant_swing': hang((0, -1, 0.2 * squash)), 'scythe_ribbon_swing': hang((0, -1, -0.2 * squash)),
    })
    p.update(SCYTHE_UP_R)
    return p


def hurt_pose(k):
    """Thrown back by a blow: k = 1 at the impact, 0 recovered."""
    return with_hands({
        'hips': local((-8 * k, 0, 0)),
        'torso': local((-24 * k, 0, 0)), 'head_float': local((-18 * k, 0, 4 * k)),
        'thigh.R': aim((-0.12, -1, 0.45 * k)), 'shin.R': aim((-0.05, -1, -0.15 * k)),
        'thigh.L': aim((0.12, -1, 0.3 * k)), 'shin.L': aim((0.05, -1, -0.35 * k)),
        'upper_arm.L': aim((0.9, 0.3 * k - 0.6 * (1 - k), -0.3 * k)), 'forearm.L': aim((0.8, 0.5 * k - 0.5 * (1 - k), 0.0)),
        'hand.L': hand((0, 0, 1), (1, 0.2, 0)),
        'upper_arm.R': aim((-0.9, 0.35 * k - 0.6 * (1 - k), -0.2 * k)), 'forearm.R': aim((-0.6, 0.6 * k, 0.4)),
        'hand.R': hand((-0.3, 1, 0.1), (-0.5, 0, 0.8)),
        'scythe_pendant_swing': hang((0, -1, 0.5 * k)), 'scythe_ribbon_swing': hang((0, -1, 0.6 * k)),
    }, left=RELAXED_L)


ROLL_CROUCH = with_hands({
    'torso': local((38, 0, 0)), 'head_float': local((18, 0, 0)),
    'plant': STANCE_FEET,
    'offset': {'hips': (0, -0.26, 0.04)},
    'upper_arm.L': aim((0.3, -0.7, 0.65)), 'forearm.L': aim((-0.2, -0.2, 0.9)), 'hand.L': hand((0, 0.3, 1), (-0.5, -0.4, 0.6)),
    'upper_arm.R': aim((-0.3, -0.75, 0.6)), 'forearm.R': aim((0.15, -0.1, 0.95)), 'hand.R': hand((0, 0.35, -1), (0.6, -0.5, 0.4)),
}, left=FIST_L)
# The tuck: a ball, knees to chest, arms round the knees. The scythe lies
# sideways along the roll's axis, so as he rolls it simply turns in his fist
# and stays still, rather than sweeping through the floor.
_TUCK_POSE = with_hands({
    'torso': local((88, 0, 0)), 'head_float': local((40, 0, 0)),
    'thigh.R': aim((-0.14, 0.6, 1)), 'shin.R': aim((0, -0.35, -1)), 'foot.R': aim((0, -0.6, -0.8)),
    'thigh.L': aim((0.14, 0.6, 1)), 'shin.L': aim((0, -0.35, -1)), 'foot.L': aim((0, -0.6, -0.8)),
    'upper_arm.L': aim((0.25, -0.85, 0.5)), 'forearm.L': aim((-0.35, -0.2, 0.9)), 'hand.L': hand((0, 0.4, 1), (-0.8, -0.2, 0.3)),
}, left=FIST_L)


def _grim_mesh_points():
    import struct
    d = open(os.path.join(ASSETS, 'grim', 'grim.mesh'), 'rb').read()
    n = struct.unpack_from('<I', d, 8)[0]
    o, pts = 12, {}
    for _ in range(n):
        ln = struct.unpack_from('<H', d, o)[0]
        name = d[o + 2:o + 2 + ln].decode()
        o += 2 + ln
        vc = struct.unpack_from('<I', d, o)[0]
        o += 4
        rec = np.frombuffer(d, dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('c', 'u1', 4)], count=vc, offset=o)
        o += vc * 28
        solid = rec['p'][rec['c'][:, 3] == 255]
        pts[name] = solid[::13].astype(float)
    return pts


def _ball(pose):
    """Centre (from the hips) and rolling radius of Grim's model in a pose,
    rolling about the sideways (x) axis."""
    PREV_WORLD.clear()
    angles, pos, _ = solve(pose)
    world, P = {}, {}
    for name, parent, _r in BONES:
        pw = world[parent] if parent else np.eye(3)
        pp = P[parent] if parent else np.zeros(3)
        world[name] = pw @ euler(angles[name])
        P[name] = pp + pw @ pos[name]
    allp = np.vstack([(world[b] @ v.T).T + P[b] for b, v in _grim_mesh_points().items() if b in world])
    lo, hi = allp.min(0), allp.max(0)
    centre = np.array([0.0, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2])
    radius = float(np.max(np.hypot(allp[:, 1] - centre[1], allp[:, 2] - centre[2])))
    return centre - P['hips'], radius, centre


# Place the right fist (and so the scythe) by the ball's centre line, where it
# hardly moves as he rolls.
_c, _r, _abs = _ball(_TUCK_POSE)
_TUCK_POSE['reach_r'] = (_abs + np.array([-0.42, 0.0, 0.0]), np.array([-1.0, 0.0, 0.05]), np.array([0.0, 1.0, 0.1]))
ROLL_TUCK = as_local(_TUCK_POSE)
PREV_WORLD.clear()
_a, _p, _ = solve(_TUCK_POSE)
SCYTHE_IN_ROLL = LAST_WORLD['scythe'].copy()
# Centre of the tucked ball from the hips, and its rolling radius, from the model.
BALL_CENTRE, BALL_RADIUS, _ = _ball(_TUCK_POSE)


def roll_key(spin):
    """The tuck, spun spin degrees forward about the ball's centre, which rolls
    along just touching the ground."""
    p = {k: v for k, v in ROLL_TUCK.items() if k != 'offset'}
    p['hips'] = local((spin, 0, 0))
    centre = np.array([0.0, BALL_RADIUS + 0.01, 0.0])
    hips = centre - rx(math.radians(spin)) @ BALL_CENTRE
    p['offset'] = {'hips': tuple(hips - REST['hips'])}
    p['scythe'] = ('world', SCYTHE_IN_ROLL)
    return p


# The ball spins only as far as the moment his feet meet the floor (about
# 292 degrees, measured from the model: spinning on to a full turn lifted them
# off again, so he landed twice). He opens out onto his feet into a crouch and
# the roll ends there; the game plays the landing squash after it.
ROLL_LAND_SPIN = 292
ROLL = [(0.00, ROLL_CROUCH)] + [(0.07 + 0.26 * k / 8, roll_key(ROLL_LAND_SPIN * k / 8)) for k in range(9)] + [
    (0.38, ROLL_CROUCH),
]

ANIMS = [
    ('idle', IDLE_TIME, True, IDLE),
    ('run', 0.5, True, [(t * 0.5 / 8, run(t / 8)) for t in range(8)]),
    ('jump', 0.42, False, [(0.0, jump_pose(0)), (0.12, jump_pose(1)), (0.28, jump_pose(2)), (0.42, jump_pose(2))]),
    ('fall', 0.8, True, [(0.0, fall_pose(0)), (0.2, fall_pose(0.25)), (0.4, fall_pose(0.5)), (0.6, fall_pose(0.75))]),
    ('land', 0.2, False, [(0.0, land_pose(1)), (0.08, land_pose(0.85)), (0.2, land_pose(0))]),
    ('hurt', 0.3, False, [(0.0, hurt_pose(1)), (0.08, hurt_pose(1)), (0.3, hurt_pose(0.3))]),
    ('roll', 0.38, False, ROLL),
    # The attacks (see ATTACKS above). attacks.txt sets when each one hits.
] + [(name, spec['time'], False, attack_keys(name)) for name, spec in ATTACKS.items()]


def write():
    out = []
    out.append('# Grim: rig and animations.\n'
               '# Made by tools/grim_anims.py, which describes poses as directions and turns\n'
               '# them into these keys. Re-running it overwrites this file, so make lasting\n'
               '# changes in the script. Small tweaks here still work until the next run.\n\n')
    out.append('mesh grim/grim.mesh\n')
    out.append('include grim/bones.txt\n\n')
    out.append('# The scythe joint: the middle of the grip in his right fist. In its frame the\n'
               '# shaft runs along +y and the blade points along +z.\n')
    out.append('bone scythe %7.3f %7.3f %7.3f   parent hand.R   rot %.2f %.2f %.2f\n' % (tuple(FIST_GRIP_R) + tuple(scythe_rest())))
    out.append('\n# Which scythe he carries. Swap to the other line to change it.\n')
    for f, name in (('scythes/grim_scythe.txt', "Grim's Scythe"), ('scythes/deaths_scythe.txt', "Death's Scythe")):
        out.append('%sinclude %-28s # %s\n' % ('' if f == SCYTHE_FILE else '# ', f, name))
    for name, dur, loop, keys in ANIMS:
        solved = [(t, angles, pos) for t, angles, pos, _ in solve_sequence(keys)]
        moving = set()
        moved = set()
        for _, angles, pos in solved:
            for b_, a_ in angles.items():
                if np.max(np.abs(a_ - to_euler(REST_ROT.get(b_, np.eye(3))))) > 0.01:
                    moving.add(b_)
            for b_, p_ in pos.items():
                if np.max(np.abs(p_ - REST[b_])) > 1e-4:
                    moved.add(b_)
        out.append('\nanim %s %g %s\n' % (name, dur, 'loop' if loop else 'once'))
        prev = {}
        for t, angles, pos in solved:
            for b_, _, _ in BONES:
                if b_ not in moving and b_ not in moved:
                    continue
                a_ = near(angles[b_], prev.get(b_))
                prev[b_] = a_
                if b_ in moved:
                    out.append('key %5.3f %-20s %7.4f %7.4f %7.4f   %7.2f %7.2f %7.2f\n' % ((t, b_) + tuple(pos[b_]) + tuple(a_)))
                else:
                    out.append('rot %5.3f %-20s %7.2f %7.2f %7.2f\n' % ((t, b_) + tuple(a_)))
    path = os.path.join(ASSETS, 'grim.txt')
    open(path, 'w').write(''.join(out))
    print('wrote', os.path.normpath(path))
    for name, _, _, keys in ANIMS:
        worst = 1.0
        PREV_WORLD.clear()
        for t, p in keys:
            STRETCH_L[0] = 1.0
            _, _, info = solve(p)
            PREV_WORLD.clear()
            PREV_WORLD.update(LAST_WORLD)
            worst = max([worst, STRETCH_L[0]] + list(info.values()))
        PREV_WORLD.clear()
        if worst > 1.001:
            print('  %s: arms stretch up to %.0f%% to reach' % (name, (worst - 1) * 100))


if __name__ == '__main__':
    write()
