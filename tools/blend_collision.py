"""Reads a map's collision mesh from a .blend file and writes the engine's
collision file, plus a list of the map's markers (its empties).

    python tools/blend_collision.py the_cell.blend assets/platformer/maps/the_cell/collision.txt

Every mesh object whose name starts with COL_ is collision. Each separate
piece of it must be an upright prism: a flat top, a flat bottom and straight
up-and-down sides (any outline, holes allowed, like a ring of wall). That
covers floors, walls, steps, crates and ledges; slopes are not supported yet
and are reported. Each piece becomes

    solid YMIN YMAX
    edge X1 Z1 X2 Z2        one line per side, its outline seen from above

in engine coordinates (y up, metres). Things stand on a solid's top, bump
into its sides, and hit their heads on its bottom.

The markers (empties: player_start, enemy_00, ...) go to markers.txt next to
the collision file, in engine coordinates, for placing things in the level.
"""
import os
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from blend_to_grim import Reader, local_matrix, object_triangles, to_engine


def pieces(V):
    """Splits triangles (n, 3, 3) into connected pieces (lists of triangle indices)."""
    key = np.round(V.reshape(-1, 3), 4)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.reshape(-1, 3)
    parent = list(range(inv.max() + 1))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for a, b, c in inv:
        for x in (b, c):
            ra, rx = find(a), find(x)
            if ra != rx:
                parent[ra] = rx
    groups = defaultdict(list)
    for i, (a, _, _) in enumerate(inv):
        groups[find(a)].append(i)
    return list(groups.values())


def main(blend_path, out_path):
    rd = Reader(blend_path)
    bl = rd.bl
    objects = {bl.name(b)[2:]: b for b in bl.blocks if b['code'] == 'OB'}
    obptr = {b['old']: b for b in objects.values()}
    meptr = {b['old']: b for b in bl.blocks if b['code'] == 'ME'}
    maptr = {b['old']: b for b in bl.blocks if b['code'] == 'MA'}

    def world(b):
        o = b['off']
        m = local_matrix(bl, o)
        parent = obptr.get(bl.get('Object', o, 'parent'))
        if parent:
            pinv = np.array(bl.get('Object', o, 'parentinv')).reshape(4, 4).T
            m = world(parent) @ pinv @ m
        return m

    tris = []
    for name, b in sorted(objects.items()):
        if not name.startswith('COL_') or bl.get('Object', b['off'], 'type') != 1:
            continue
        me = meptr.get(bl.get('Object', b['off'], 'data'))
        if me:
            v = object_triangles(rd, me, world(b), maptr, np.zeros(3))[0]
            tris.append(v.reshape(-1, 3, 3))
    if not tris:
        raise SystemExit('no COL_ mesh objects in ' + blend_path)
    V = np.concatenate(tris)

    out = ['# Collision for the map, made by tools/blend_collision.py from %s.' % os.path.basename(blend_path),
           '# Do not edit by hand: change the COL_ objects in Blender and re-run it.', '']
    skipped = 0
    count = 0
    for ids in pieces(V):
        T = V[ids]
        ys = T[..., 1]
        y0, y1 = float(ys.min()), float(ys.max())
        n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
        n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
        side = np.abs(n[:, 1]) < 0.05
        flat = np.abs(n[:, 1]) > 0.999
        levels_ok = np.all(np.isclose(T[flat][..., 1], y0, atol=1e-3) | np.isclose(T[flat][..., 1], y1, atol=1e-3))
        if not np.all(side | flat) or not levels_ok:
            skipped += 1
            c = T.reshape(-1, 3).mean(0)
            print('skipped a piece that is not an upright prism, near (%.1f, %.1f, %.1f)' % tuple(c))
            continue
        # Each side face, seen from above, is a segment. Where two blocks of a
        # piece touch, their faces there point opposite ways and cancel out,
        # so only the outline is left.
        weight = defaultdict(float)
        for t, nn in zip(T[side], n[side]):
            pts = sorted({(round(float(p[0]), 4), round(float(p[2]), 4)) for p in t})
            if len(pts) != 2:
                continue
            (ax, az), (bx, bz) = pts
            # +1 if the face points to the left of a->b, -1 if to the right; area-weighted
            area = 0.5 * np.linalg.norm(np.cross(t[1] - t[0], t[2] - t[0]))
            weight[tuple(pts)] += area * np.sign((bx - ax) * nn[2] - (bz - az) * nn[0])
        edges = [e for e, w in weight.items() if abs(w) > 1e-4]
        out.append('solid %.4f %.4f' % (y0, y1))
        out += ['edge %.4f %.4f %.4f %.4f' % (a[0], a[1], b[0], b[1]) for a, b in sorted(edges)]
        out.append('')
        count += 1
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    open(out_path, 'w').write('\n'.join(out))

    markers = ['# Markers (empties) in %s, in engine coordinates (y up, metres).' % os.path.basename(blend_path),
               '# Made by tools/blend_collision.py, for placing things in the level file.', '']
    for name, b in sorted(objects.items()):
        if bl.get('Object', b['off'], 'type') == 0:
            p = to_engine(world(b)[:3, 3])
            markers.append('marker %-20s %8.2f %7.2f %8.2f' % (name, p[0], p[1], p[2]))
    mpath = os.path.join(os.path.dirname(os.path.abspath(out_path)), 'markers.txt')
    open(mpath, 'w').write('\n'.join(markers) + '\n')
    print('%s: %d solids%s; %s: %d markers' % (out_path, count, ' (%d skipped)' % skipped if skipped else '',
                                              mpath, len(markers) - 3))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
