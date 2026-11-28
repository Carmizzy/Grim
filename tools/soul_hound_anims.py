"""Writes the Soul Hounds', Soul Cats' and Soul Bears' rigs and animations
(the cats and bears have the hound's bones, named cat_* and bear_*, and its
moves; the bears also charge and slash):
assets/platformer/enemies/soul_hound/soul_hound.txt (the biter),
assets/platformer/enemies/soul_hound_red/soul_hound_red.txt (the red one,
which spits fireballs) and assets/platformer/enemies/hound_fireball/hound_fireball.txt.

    python tools/soul_hound_anims.py

Its bones come from tools/soul_hound_parts.txt. In its frame +y is up, +z
the way it faces, +x its left; its origin is on the ground between its feet.
Angles are degrees, applied y, then x, then z, like the engine:
  * legs hang down: a positive x pitch swings a leg back, a negative one
    forward;
  * body, head: a positive x pitch tips them nose-down;
  * jaw: a positive x pitch opens it; tail: positive lifts it.

The game plays: idle, run (looping, sped up with its speed), windup (the
crouch before it pounces), lunge (the pounce), hurt; the red one also aim
(the warning before a fireball) and spit. Both have the same bones.
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ENEMIES = os.path.join(HERE, '..', 'assets', 'platformer', 'enemies')
DIR = os.path.join(ENEMIES, 'soul_hound')
OUT = os.path.join(DIR, 'soul_hound.txt')
RED_OUT = os.path.join(ENEMIES, 'soul_hound_red', 'soul_hound_red.txt')
SHOT_OUT = os.path.join(ENEMIES, 'hound_fireball', 'hound_fireball.txt')

P = 'hound_'   # the bone names' prefix of the model being written
REST = {}


def use_model(folder, prefix):
    """Writes for this model next: its bones' rest places and their prefix."""
    global P, REST, PARENT
    P = prefix
    REST = {}
    PARENT = {}
    for line in open(os.path.join(ENEMIES, folder, 'bones.txt')):
        t = line.split()
        if t and t[0] == 'bone':
            REST[t[1]] = tuple(float(x) for x in t[2:5])
            PARENT[t[1]] = t[6] if len(t) > 6 and t[5] == 'parent' else None

SIDES = (('L', 1), ('R', -1))


def has(bone):
    """Whether the model being written has this bone (the hounds and cats have
    the refined skeleton: chest, neck, brows, tongue, a tail in three or four,
    wrists, hocks and toes, and the cats ears; the bears have the first,
    simpler one)."""
    return P + bone in REST


# --- Placing a paw: side-on (pitch only) forward kinematics and a two-joint
# leg solver, so a pose can say where a paw goes and get the angles that put
# it there for this model's own leg lengths.

def _rot(v, deg):
    a = math.radians(deg)
    y, z = v
    return (y * math.cos(a) - z * math.sin(a), y * math.sin(a) + z * math.cos(a))


def _local(p, bone):
    """Its offset from its parent (y, z) and its own pitch, in pose p."""
    v = p.get(bone)
    if v and v[0] == 'pos':
        return (v[1][1], v[1][2]), v[2][0]
    return (REST[bone][1], REST[bone][2]), (v[0] if v else 0.0)


def _world(p, bone):
    """Where its pivot is (y, z, in the model) and its total pitch."""
    off, pitch = _local(p, bone)
    par = PARENT[bone]
    if par is None:
        return off, pitch
    (py, pz), ptot = _world(p, par)
    r = _rot(off, ptot)
    return (py + r[0], pz + r[1]), ptot + pitch


def rest_paw(leg, s):
    """Where a paw's pivot is at rest (y, z)."""
    return _world({}, P + leg + '_paw.' + s)[0]


def plant(p, leg, s, at, mid=0.0, toes=0.0, bend=-1):
    """Puts the paw of leg ('fore' or 'hind') side s at at=(y, z) in the
    model, flat, by turning the upper leg and its elbow (stifle), with the
    wrist (hock) at mid degrees. Of the two ways the joint could bend it takes
    the one whose elbow (stifle) angle has the sign of bend. Call it after the
    body and spine are posed."""
    upper, lower = P + leg + '_upper.' + s, P + leg + '_lower.' + s
    joint = P + ('fore_wrist.' if leg == 'fore' else 'hind_hock.') + s
    paw = P + leg + '_paw.' + s
    own = p.get(upper, (0, 0, 0))
    (sy, sz), tot = _world(p, upper)
    base = tot - own[0]
    o1 = (REST[lower][1], REST[lower][2])
    pr = _rot((REST[paw][1], REST[paw][2]), mid)
    d = (REST[joint][1] + pr[0], REST[joint][2] + pr[1])
    l1, l2 = math.hypot(*o1), math.hypot(*d)
    # Out of reach (the leg would have to be longer): slide the paw along the
    # ground towards under the shoulder until it can touch, rather than let it
    # dangle above the ground.
    ty, tz = at
    for _ in range(60):
        if math.hypot(ty - sy, tz - sz) <= l1 + l2 - 0.003:
            break
        tz += 0.01 if tz < sz else -0.01
    t = _rot((ty - sy, tz - sz), -base)
    dist = min(max(math.hypot(*t), abs(l1 - l2) + 1e-4), l1 + l2 - 1e-4)
    ang = lambda v: math.degrees(math.atan2(v[1], v[0]))
    alpha = math.degrees(math.acos((l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)))
    best = None
    for sgn in (1, -1):
        a = ang(t) + sgn * alpha - ang(o1)
        e1 = _rot(o1, a)
        e = ang((t[0] - e1[0], t[1] - e1[1])) - ang(d) - a
        e = (e + 180) % 360 - 180
        a = (a + 180) % 360 - 180
        score = (0 if e * bend >= 0 else 1000) + abs(a)
        if best is None or score < best[0]:
            best = (score, a, e)
    _, a, e = best
    p[upper] = (a, own[1], own[2])
    p[lower] = (e, 0, 0)
    p[joint] = (mid, 0, 0)
    p[paw] = (-(base + a + e + mid), 0, 0)
    p[P + leg + '_toes.' + s] = (toes, 0, 0)


def legs(p, fore, fore_bend, hind, hind_bend, spread=0.0, wrist=None, hock=None, toes=None):
    """Each leg pair: (left, right) swing of the upper leg, and how much the
    lower leg folds (positive folds the fore paw back, the hind hock forward).
    With the refined skeleton, wrist (left, right) folds the fore paw back at
    the wrist (default: part of fore_bend), hock straightens the hind foot
    against the shin (default: half of hind_bend), and toes curls the toes
    (positive curls them under)."""
    for i, ((s, sign), f, fb, h, hb) in enumerate(zip(SIDES, fore, fore_bend, hind, hind_bend)):
        p[P + 'fore_upper.' + s] = (f, 0, sign * spread)
        p[P + 'hind_upper.' + s] = (h, 0, sign * spread)
        if not has('fore_wrist.' + s):
            p[P + 'fore_lower.' + s] = (fb, 0, 0)
            p[P + 'fore_paw.' + s] = (-0.5 * (f + fb), 0, 0)        # paw stays near flat
            p[P + 'hind_lower.' + s] = (-hb, 0, 0)
            p[P + 'hind_paw.' + s] = (-0.5 * (h - hb), 0, 0)
            continue
        wr = wrist[i] if wrist else 0.45 * fb
        el = fb - wr if not wrist else fb
        ho = hock[i] if hock else 0.5 * hb
        p[P + 'fore_lower.' + s] = (el, 0, 0)                   # the elbow
        p[P + 'fore_wrist.' + s] = (wr, 0, 0)                   # the wrist
        # The paw: flat under it on the ground, carried curled as the wrist folds.
        p[P + 'fore_paw.' + s] = (-0.5 * (f + el) - 0.15 * max(0.0, wr), 0, 0)
        p[P + 'hind_lower.' + s] = (-hb, 0, 0)                  # the stifle
        p[P + 'hind_hock.' + s] = (ho, 0, 0)                    # the hock
        p[P + 'hind_paw.' + s] = (-0.5 * (h - hb + ho), 0, 0)
        t = toes[i] if toes else 0.0
        p[P + 'fore_toes.' + s] = (t, 0, 0)
        p[P + 'hind_toes.' + s] = (t, 0, 0)


def spine(p, chest=0.0, neck=0.0, head=(0.0, 0.0, 0.0)):
    """The head and, with the refined skeleton, the chest and neck. head is
    where the head points relative to the hips (pitch, yaw, roll), as the
    simple skeleton has it; with a chest and neck, chest flexes the back
    (positive: nose down, the back arching) and neck takes that much of the
    head's pitch and yaw, so the head still ends up the same way."""
    hp, hy, hr = head
    if not has('chest'):
        p[P + 'head'] = (hp, hy, hr)
        return
    p[P + 'chest'] = (chest, 0, 0)
    p[P + 'neck'] = (neck, 0.45 * hy, 0)
    p[P + 'head'] = (hp - chest - neck, 0.55 * hy, hr)


def tail(p, lift, sway=0.0, lift2=None, sway2=None, lift3=None, sway3=None, curl=0.0):
    """The tail (positive lift raises it). With the three-part tail, its
    middle and tip follow (lift2/sway2, lift3/sway3: the same motion a moment
    later, for a whip that travels down it) and curl tightens its curl."""
    p[P + 'tail'] = (lift, sway, 0)
    if not has('tail2'):
        return
    l2 = lift if lift2 is None else lift2
    s2 = sway if sway2 is None else sway2
    l3 = l2 if lift3 is None else lift3
    s3 = s2 if sway3 is None else sway3
    p[P + 'tail2'] = (0.5 * l2 + curl, 0.8 * s2, 0)
    p[P + 'tail3'] = (0.4 * l3 + 1.4 * curl, 0.9 * s3, 0)
    if has('tail4'):                                   # the cats' hooked tip
        p[P + 'tail4'] = (0.3 * l3 + 1.2 * curl, s3, 0)


def face(p, anger=0.0, tongue=0.0, ears=0.0):
    """With the refined skeleton: brows drawn down into a snarl (anger 0..1),
    the tongue (positive lolls it down) and, on a cat, its ears (1: laid
    flat back and out; negative: pricked forward)."""
    if has('ear.L'):
        p[P + 'ear.L'] = (-38 * ears, 0, -24 * max(0.0, ears))
        p[P + 'ear.R'] = (-38 * ears, 0, 24 * max(0.0, ears))
    if has('brow.L'):
        p[P + 'brow.L'] = (4 * anger, 0, 14 * anger)            # inner ends down: a V
        p[P + 'brow.R'] = (4 * anger, 0, -14 * anger)
    if has('tongue'):
        p[P + 'tongue'] = (tongue, 0, 0)


def body(p, dy=0.0, dz=0.0, pitch=0.0, roll=0.0):
    rx, ry, rz = REST[P + 'body']
    p[P + 'body'] = ('pos', (rx, ry + dy, rz + dz), (pitch, 0, roll))


def idle(u):
    """Breathing and a low growl: head low and forward, jaw working."""
    w = 2 * math.pi * u
    p = {}
    body(p, dy=0.01 * math.sin(w), pitch=1.5 * math.sin(w))
    # The chest swells with each breath; the neck stays low, the head turns.
    spine(p, chest=-1.5 * math.sin(w), neck=3, head=(6 + 3 * math.sin(w + 0.6), 6 * math.sin(w * 0.5), 0))
    growl = max(0.0, math.sin(2 * w))
    p[P + 'jaw'] = (6 + 5 * growl, 0, 0)
    tail(p, 4 * math.sin(w - 0.8), 8 * math.sin(w * 0.5 - 0.5),
         4 * math.sin(w - 1.5), 8 * math.sin(w * 0.5 - 1.1), 4 * math.sin(w - 2.2), 8 * math.sin(w * 0.5 - 1.7))
    face(p, anger=0.5 + 0.3 * growl, tongue=2 * growl)
    b = 1.5 * math.sin(w)
    legs(p, (b, b), (0, 0), (-b, -b), (0, 0), toes=(-3, -3))
    return p


def run(u):
    """A gallop, one stride: both forelegs reach, then both hind legs drive,
    each pair a little apart; the back rocks and the head bobs with it."""
    w = 2 * math.pi * u
    f = [math.sin(w), math.sin(w - 0.35)]                 # forelegs (left leads)
    h = [math.sin(w + math.pi), math.sin(w + math.pi - 0.35)]
    p = {}
    body(p, dy=0.06 * math.sin(2 * w - 0.6), pitch=6 * math.sin(w + 0.4))
    p[P + 'jaw'] = (14 + 6 * math.sin(2 * w), 0, 0)
    if not has('fore_wrist.L'):
        p[P + 'head'] = (8 - 6 * math.sin(w + 0.9), 0, 0)
        p[P + 'tail'] = (10 + 10 * math.sin(w - 1.2), 6 * math.sin(w), 0)
        legs(p,
             [-38 * x for x in f], [30 * max(0.0, -c) for c in (math.cos(w), math.cos(w - 0.35))],
             [-34 * x for x in h], [34 * max(0.0, -c) for c in (math.cos(w + math.pi), math.cos(w + math.pi - 0.35))])
        return p
    # The refined hound: the back flexes and stretches with the stride (arched
    # as its legs gather under it, long as they reach out), the neck carries
    # the head steady, the tail whips, the tongue lolls.
    spine(p, chest=7 * math.sin(w + math.pi), neck=4 - 4 * math.sin(w + 0.9), head=(8 - 6 * math.sin(w + 0.9), 0, 0))
    tail(p, 10 + 10 * math.sin(w - 1.2), 6 * math.sin(w),
         10 + 12 * math.sin(w - 1.9), 6 * math.sin(w - 0.7), 10 + 14 * math.sin(w - 2.6), 8 * math.sin(w - 1.4))
    face(p, anger=0.3, tongue=10 + 6 * math.sin(2 * w))
    # Each paw follows its own path: flat on the ground while it is down and
    # driving back under the body, then lifted in an arc as it swings forward,
    # the forepaw curled back at the wrist, the hind foot tucked at the hock,
    # the toes curled. The leg angles come from where the paw is (plant).
    legs(p, (0, 0), (0, 0), (0, 0), (0, 0))
    for i, (s, _) in enumerate(SIDES):
        lag = 0.35 * i
        sw = max(0.0, math.cos(w - lag))                  # a foreleg's swing (0: down)
        y0, z0 = rest_paw('fore', s)
        plant(p, 'fore', s, (y0 + 0.32 * sw, z0 + 0.52 * math.sin(w - lag) + 0.04), mid=-2 + 75 * sw,
              toes=-6 + 25 * sw)
        sw = max(0.0, -math.cos(w - lag))                 # a hind leg's
        y0, z0 = rest_paw('hind', s)
        plant(p, 'hind', s, (y0 + 0.26 * sw, z0 - 0.46 * math.sin(w - lag) - 0.02), mid=-12 + 40 * sw,
              toes=-6 + 25 * sw)
    return p


def windup():
    """Crouched to pounce: chest down, haunches up, head low, jaw open. The warning."""
    p = {}
    body(p, dy=-0.14, dz=-0.05, pitch=10)
    spine(p, chest=6, neck=-8, head=(-4, 0, 0))         # eyes up at Grim
    p[P + 'jaw'] = (30, 0, 0)
    tail(p, 18, 0, 22, 0, 26, 0)                        # held stiff and high
    face(p, anger=1.0, tongue=-4)
    if has('fore_wrist.L'):
        # The refined skeleton crouches properly: elbows tucked back, forearms
        # angled forward, paws flat on the ground a little ahead and behind
        # where they stand, claws dug in; ears flat on a cat.
        face(p, anger=1.0, tongue=-4, ears=1.0)
        legs(p, (0, 0), (0, 0), (0, 0), (0, 0), spread=3)
        for s, _ in SIDES:
            fy, fz = rest_paw('fore', s)
            hy, hz = rest_paw('hind', s)
            plant(p, 'fore', s, (fy, fz + 0.08), mid=-4, toes=14)
            plant(p, 'hind', s, (hy, hz - 0.06), mid=-12, toes=14)
    else:
        legs(p, (-12, -12), (30, 30), (18, 18), (36, 36), spread=3)
    return p


def lunge(u):
    """The pounce: stretched out, forelegs reaching for Grim, hind legs
    pushed out behind, jaw wide; it snaps shut at the end."""
    p = {}
    body(p, dy=0.08, pitch=-8 + 10 * u)
    spine(p, chest=-6 + 4 * u, neck=-4, head=(-6, 0, 0))   # stretched out long
    p[P + 'jaw'] = (44 if u < 0.7 else 44 - 36 * (u - 0.7) / 0.3, 0, 0)
    tail(p, -10, 0, -14, 0, -18, 0)                       # streaming out behind
    face(p, anger=1.0)
    # Forepaws cocked up to strike, claws splayed; hind toes curled from the push.
    legs(p, (-62, -58), (-10, -12), (52, 48), (-8, -6), wrist=(-14, -12), hock=(-10, -8), toes=(-22, -20))
    for s, _ in SIDES:
        if has('hind_toes.' + s):
            p[P + 'hind_toes.' + s] = (24, 0, 0)
    return p


def hurt():
    """Struck: flinches sideways, head jerked back, legs braced."""
    p = {}
    body(p, dy=-0.04, pitch=-6, roll=8)
    spine(p, chest=-5, neck=-8, head=(-18, 10, 6))
    p[P + 'jaw'] = (30, 0, 0)
    tail(p, -12, 0, -16, 6, -20, 10, curl=-6)             # tucked
    face(p, anger=0.2, tongue=8)
    legs(p, (8, -6), (16, 10), (-8, 6), (12, 14), spread=6, toes=(-10, -10))
    return p


def aim():
    """Planted to spit: chest up, head raised at Grim, jaw open wide, the fire
    building in its throat. The warning (the game holds it while it aims)."""
    p = {}
    body(p, dy=-0.04, dz=-0.04, pitch=-6)
    spine(p, chest=-5, neck=-10, head=(-14, 0, 0))        # chest out, neck raised
    p[P + 'jaw'] = (38, 0, 0)
    tail(p, 20, 0, 24, 0, 28, 0)
    face(p, anger=0.8, tongue=-6)                         # tongue drawn back from the fire
    planted(p)
    return p


def planted(p):
    """Braced to spit or breathe fire (aim, spit, breath): four paws flat on
    the ground where they stand, however its body moves over them."""
    if has('fore_wrist.L'):
        legs(p, (0, 0), (0, 0), (0, 0), (0, 0), spread=5)
        for s, _ in SIDES:
            plant(p, 'fore', s, rest_paw('fore', s), mid=-3, toes=12)
            plant(p, 'hind', s, rest_paw('hind', s), mid=-16, toes=12)
    else:
        legs(p, (-6, -6), (10, 10), (10, 10), (20, 20), spread=5)


def spit(u):
    """The spit: the head snaps forward and down, the body kicks back."""
    p = {}
    k = math.sin(math.pi * min(1.0, u * 1.6))
    body(p, dy=-0.04, dz=-0.04 - 0.08 * k, pitch=-6 + 10 * k)
    # The neck snaps forward with the head, the chest drops behind it.
    spine(p, chest=-5 + 9 * k, neck=-10 + 14 * k, head=(-14 + 26 * k, 0, 0))
    p[P + 'jaw'] = (38 + 8 * k - 30 * max(0.0, u - 0.6) / 0.4, 0, 0)
    tail(p, 20 - 10 * k, 0, 24 - 14 * k, 0, 28 - 18 * k, 0)
    face(p, anger=1.0, tongue=-6 + 4 * k)
    planted(p)
    return p


def charge(u):
    """The Soul Bear's charge: a heavy, head-down gallop, jaws wide."""
    p = run(u)
    p[P + 'head'] = (14 + 4 * math.sin(2 * math.pi * u), 0, 0)
    p[P + 'jaw'] = (38, 0, 0)
    return p


def slash(u, side):
    """The Soul Bear's paw slash (side 1: its left paw, -1: its right): it
    rears a little, raises the paw high and out (the warning), then swipes it
    down and across in front of it."""
    s = 'L' if side > 0 else 'R'
    raise_k = min(1.0, u / 0.55)
    swipe = max(0.0, (u - 0.6) / 0.4)
    e = swipe * swipe * (3 - 2 * swipe)
    p = idle(0)
    body(p, dy=0.08 * raise_k * (1 - e), pitch=-10 * raise_k + 18 * e, roll=side * (-6 * raise_k + 10 * e))
    p[P + 'head'] = (-10 * raise_k + 12 * e, side * 10 * e, 0)
    p[P + 'jaw'] = (30 * raise_k, 0, 0)
    up = -90 * raise_k + 115 * e                 # the paw up and forward, then down and back
    p[P + 'fore_upper.' + s] = (up, 0, side * (40 * raise_k - 60 * e))   # out to the side, then across
    p[P + 'fore_lower.' + s] = (-50 * raise_k + 45 * e, 0, 0)            # elbow bent, claws forward
    p[P + 'fore_paw.' + s] = (-20 * raise_k, 0, 0)
    return p


def breath(u):
    """The red Soul Cat's fire breath: head low and thrust out, jaw wide,
    braced, the head sweeping a little as the flames pour out."""
    p = {}
    k = min(1.0, u / 0.15)
    body(p, dy=-0.05 * k, dz=0.03 * k, pitch=6 * k)
    spine(p, chest=3 * k, neck=2 * k, head=(4 * k + 3 * math.sin(u * 18), 5 * math.sin(u * 7), 0))
    p[P + 'jaw'] = (48 * k, 0, 0)
    tail(p, 25 * k, 10 * math.sin(u * 9), 30 * k, 10 * math.sin(u * 9 - 0.8), 34 * k, 12 * math.sin(u * 9 - 1.6))
    face(p, anger=k, ears=0.8 * k)
    if has('fore_wrist.L'):
        planted(p)
    else:
        legs(p, (-10, -10), (14, 14), (12, 12), (22, 22), spread=6)
    return p


def sneak(u):
    """The cats' stalk, as they slink wide round Grim to get behind him:
    belly low, head low and level, ears flat, the tail held low and long with
    its tip flicking, short low strides with the paws barely lifting."""
    w = 2 * math.pi * u
    p = {}
    body(p, dy=-0.17, pitch=1.5 * math.sin(2 * w))   # level: no sway, so the planted paws stay put
    spine(p, chest=4, neck=-8, head=(14 + 2 * math.sin(2 * w), 3 * math.sin(w), 0))
    p[P + 'jaw'] = (5, 0, 0)
    tail(p, -22 + 3 * math.sin(w), 5 * math.sin(w), -8, 6 * math.sin(w - 0.7), 6 * math.sin(3 * w), 14 * math.sin(2 * w - 1.4),
         curl=-18)
    face(p, anger=0.6, ears=1.0)
    legs(p, (0, 0), (0, 0), (0, 0), (0, 0))
    # Diagonal pairs (left fore with right hind), each paw down 60% of the
    # stride, sliding back under it, then lifted a little and swung forward.
    reach, lift, down = 0.2, 0.07, 0.6
    for leg, s, phase in (('fore', 'L', 0.0), ('hind', 'R', 0.0), ('fore', 'R', 0.5), ('hind', 'L', 0.5)):
        y0, z0 = rest_paw(leg, s)
        q = (u + phase) % 1.0
        if q < down:
            z, y, up = z0 + reach * (1 - 2 * q / down), y0, 0.0
        else:
            k = (q - down) / (1 - down)
            z, y, up = z0 - reach * math.cos(math.pi * k), y0 + lift * math.sin(math.pi * k), math.sin(math.pi * k)
        if leg == 'fore':
            plant(p, leg, s, (y, z + 0.04), mid=-4 + 35 * up, toes=6 + 18 * up)
        else:
            plant(p, leg, s, (y, z - 0.03), mid=-12 + 18 * up, toes=6 + 18 * up)
    return p


def write_keys(f, t, pose):
    for b in sorted(pose):
        v = pose[b]
        if v[0] == 'pos':
            (x, y, z), (rx, ry, rz) = v[1], v[2]
            f.write('key %.3f %-20s %8.4f %8.4f %8.4f   %7.2f %7.2f %7.2f\n' % (t, b, x, y, z, rx, ry, rz))
        else:
            f.write('rot %.3f %-20s %7.2f %7.2f %7.2f\n' % (t, b, v[0], v[1], v[2]))


def write_hound(path, title, mesh, red, stride=0.42, breath_time=0.0, bear=False, stalk=0.0):
    with open(path, 'w') as f:
        f.write('# %s: rig and animations.\n'
                '# Made by tools/soul_hound_anims.py; re-running it overwrites this file.\n\n'
                'mesh %s\ninclude bones.txt\n\n' % (title, mesh))
        f.write('# Standing, growling.\nanim idle 2.0 loop\n')
        for i in range(9):
            write_keys(f, 2.0 * i / 8, idle(i / 8))
        f.write('\n# Galloping: one stride (the game speeds it up with its speed).\nanim run %.2f loop\n' % stride)
        for i in range(13):
            write_keys(f, stride * i / 12, run(i / 12))
        if stalk > 0:
            f.write('\n# Stalking: slinking low round Grim to get behind him (the game speeds it up with its speed).\n'
                    'anim sneak %.2f loop\n' % stalk)
            for i in range(17):
                write_keys(f, stalk * i / 16, sneak(i / 16))
        f.write('\n# Crouching to pounce: the warning (the game holds it here).\nanim windup 0.5 once\n')
        for t, pose in ((0.0, idle(0)), (0.3, windup()), (0.5, windup())):
            write_keys(f, t, pose)
        if bear:
            f.write('\n# The charge (loops while it lasts; it bites at the end).\nanim lunge %.2f loop\n' % (stride * 0.8))
            for i in range(13):
                write_keys(f, stride * 0.8 * i / 12, charge(i / 12))
            for name, side in (('slash_l', 1), ('slash_r', -1)):
                f.write('\n# A paw slash: raised (the warning), then swiped.\nanim %s 0.75 once\n' % name)
                for i in range(13):
                    write_keys(f, 0.75 * i / 12, slash(i / 12, side))
        else:
            f.write('\n# The pounce.\nanim lunge 0.35 once\n')
            for i in range(8):
                write_keys(f, 0.35 * i / 7, lunge(i / 7))
        f.write('\n# Hit by Grim.\nanim hurt 0.3 once\n')
        for t, pose in ((0.0, hurt()), (0.12, hurt()), (0.3, idle(0))):
            write_keys(f, t, pose)
        if red and breath_time > 0:
            f.write('\n# Drawing breath: the warning (the game holds it here).\nanim aim 0.4 once\n')
            for t, pose in ((0.0, idle(0)), (0.25, aim()), (0.4, aim())):
                write_keys(f, t, pose)
            f.write('\n# Breathing fire (as long as the breath lasts).\nanim spit %.2f once\n' % breath_time)
            for i in range(11):
                write_keys(f, breath_time * i / 10, breath(i / 10 * breath_time))
        elif red:
            f.write('\n# Aiming a fireball: the warning (the game holds it here).\nanim aim 0.4 once\n')
            for t, pose in ((0.0, idle(0)), (0.25, aim()), (0.4, aim())):
                write_keys(f, t, pose)
            f.write('\n# Spitting it.\nanim spit 0.35 once\n')
            for i in range(6):
                write_keys(f, 0.35 * i / 5, spit(i / 5))
    print('wrote', os.path.normpath(path))


def main():
    use_model('soul_hound', 'hound_')
    write_hound(OUT, 'The Soul Hound', 'soul_hound.mesh', False)
    use_model('soul_hound_red', 'hound_')
    write_hound(RED_OUT, 'The red Soul Hound (spits fireballs)', 'soul_hound_red.mesh', True)
    # The Soul Cats: the hound's bones and moves, a quicker, bounding stride.
    use_model('soul_cat', 'cat_')
    write_hound(os.path.join(ENEMIES, 'soul_cat', 'soul_cat.txt'), 'The Soul Cat', 'soul_cat.mesh', False, stride=0.34,
                stalk=0.5)
    use_model('soul_cat_red', 'cat_')
    write_hound(os.path.join(ENEMIES, 'soul_cat_red', 'soul_cat_red.txt'), 'The red Soul Cat (breathes fire)',
                'soul_cat_red.mesh', True, stride=0.34, breath_time=0.9, stalk=0.5)
    # The Soul Bears: the hound's bones (bear_*), a heavy stride, a charge
    # and paw slashes.
    use_model('soul_bear', 'bear_')
    write_hound(os.path.join(ENEMIES, 'soul_bear', 'soul_bear.txt'), 'The Soul Bear', 'soul_bear.mesh', False,
                stride=0.55, bear=True)
    use_model('soul_bear_red', 'bear_')
    write_hound(os.path.join(ENEMIES, 'soul_bear_red', 'soul_bear_red.txt'),
                'The red Soul Bear (fireballs from its back as it charges)', 'soul_bear_red.mesh', False,
                stride=0.55, bear=True)
    with open(os.path.join(ENEMIES, 'cat_breath', 'cat_breath.txt'), 'w') as f:
        f.write("# The red Soul Cat's fire breath. Made by tools/soul_hound_anims.py.\n"
                '# It pours from its base (the mouth) along +z; the game stretches it to the breath\'s reach.\n\n'
                'mesh cat_breath.mesh\ninclude bones.txt\n\n'
                '# Turning about its length, so the tongues of flame curl.\nanim spin 0.4 loop\n')
        for i in range(4):
            f.write('rot %.3f shot_flame  0 0 %d\n' % (0.4 * i / 3, 120 * i))
    print('wrote cat_breath.txt')
    with open(SHOT_OUT, 'w') as f:
        f.write('# The red Soul Hound\'s fireball. Made by tools/soul_hound_anims.py.\n'
                '# It flies nose first along +z; the game turns it to face where it goes.\n\n'
                'mesh hound_fireball.mesh\ninclude bones.txt\n\n'
                '# Turning about its line of flight.\nanim spin 0.5 loop\n')
        for i in range(4):
            f.write('rot %.3f shot_fireball  0 0 %d\n' % (0.5 * i / 3, 120 * i))
    print('wrote', os.path.normpath(SHOT_OUT))


if __name__ == '__main__':
    main()
