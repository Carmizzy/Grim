"""Makes a map's ground from a .blend file that has no collision mesh: a
height map (how high the walkable floor is, every few centimetres across
the map) and which squares of it are blocked (walls, furniture, plants,
rocks, and the sea: anywhere with no floor).

    python tools/blend_heightfield.py deaths-bungalow.blend tools/deaths_bungalow_ground.txt \
        assets/platformer/maps/deaths_bungalow/ground.hf

The rules file says which objects are floor and which to leave out
(* and ? wildcards, any number per line, # for comments):

    walk   PATTERN ...     floors: their upward faces are the ground
    ignore PATTERN ...     not solid at all (the sea, the sky, roofs, a portal's surface)
    cell   SIZE            the size of a square, in metres (default 0.25)
    step   HEIGHT          how high a step Grim can walk up (default 0.5)
    margin METRES          room round the floors (default 2)

Everything else is in the way where it stands between knee height and head
height above the floor (so a table, a wall or a tree trunk blocks, a
canopy overhead does not, and a rug or a low stone becomes part of the
floor). The game walks Grim up and down the floor, stops him at blocked
squares and at rises higher than `step`.

File (little endian): char[4] "GHF1", int32 nx, int32 nz, float x0, z0,
cell, step; then nx*nz floats (the floor's height in each square, row by row
along x, NaN where there is none), then nx*nz bytes (1 = blocked). Squares
are cell wide, the first one's corner at (x0, z0), in engine coordinates.
Also writes markers.txt next to it: the map's empties, as blend_collision.py.
"""
import fnmatch
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from blend_to_grim import Reader, local_matrix, object_triangles, to_engine

KNEE = 0.45    # above the floor: anything from here...
HEAD = 1.7     # ...to here is in the way (signs and beams overhead are not)


def read_rules(path):
    r = {'walk': [], 'ignore': [], 'cell': 0.25, 'step': 0.5, 'margin': 2.0}
    for line in open(path):
        t = line.split('#')[0].split()
        if not t:
            continue
        if t[0] in ('walk', 'ignore'):
            r[t[0]] += t[1:]
        elif t[0] in ('cell', 'step', 'margin'):
            r[t[0]] = float(t[1])
        else:
            raise SystemExit('%s: unknown keyword %s' % (path, t[0]))
    return r


def main(blend_path, rules_path, out_path):
    R = read_rules(rules_path)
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

    def match(name, pats):
        return any(fnmatch.fnmatchcase(name, p) for p in pats)

    walk, other = [], []
    for name, b in sorted(objects.items()):
        if bl.get('Object', b['off'], 'type') != 1 or match(name, R['ignore']):
            continue
        me = meptr.get(bl.get('Object', b['off'], 'data'))
        if not me:
            continue
        v = object_triangles(rd, me, world(b), maptr, np.zeros(3))[0].reshape(-1, 3, 3)
        (walk if match(name, R['walk']) else other).append(v)
    if not walk:
        raise SystemExit('no objects match the walk patterns')
    W = np.concatenate(walk)
    O = np.concatenate(other) if other else np.zeros((0, 3, 3))

    cell = R['cell']
    lo = W[..., [0, 2]].reshape(-1, 2).min(0) - R['margin']
    hi = W[..., [0, 2]].reshape(-1, 2).max(0) + R['margin']
    nx, nz = (np.ceil((hi - lo) / cell)).astype(int)
    x0, z0 = lo
    floor = np.full((nz, nx), -np.inf)

    def up_faces(T, min_up=0.55):
        n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
        ln = np.linalg.norm(n, axis=1)
        ok = ln > 1e-10
        T, n, ln = T[ok], n[ok], ln[ok]
        return T[n[:, 1] / ln > min_up]

    def raster(T, fn, sub=2):
        """Calls fn(iz, ix, heights) for the squares each triangle covers
        (seen from above), tried at sub x sub points in each square, so a
        narrow step or the edge of a tread is not missed."""
        for t in T:
            xs, zs = t[:, 0], t[:, 2]
            i0 = max(0, int(np.floor((xs.min() - x0) / cell)))
            i1 = min(nx - 1, int(np.floor((xs.max() - x0) / cell)))
            j0 = max(0, int(np.floor((zs.min() - z0) / cell)))
            j1 = min(nz - 1, int(np.floor((zs.max() - z0) / cell)))
            if i1 < i0 or j1 < j0:
                continue
            offs = (np.arange(sub) + 0.5) / sub
            cx = x0 + (np.repeat(np.arange(i0, i1 + 1), sub) + np.tile(offs, i1 - i0 + 1)) * cell
            cz = z0 + (np.repeat(np.arange(j0, j1 + 1), sub) + np.tile(offs, j1 - j0 + 1)) * cell
            X, Z = np.meshgrid(cx, cz)
            (ax, ay, az), (bx, by, bz), (qx, qy, qz) = t
            d = (bz - qz) * (ax - qx) + (qx - bx) * (az - qz)
            if abs(d) < 1e-12:
                continue
            l1 = ((bz - qz) * (X - qx) + (qx - bx) * (Z - qz)) / d
            l2 = ((qz - az) * (X - qx) + (ax - qx) * (Z - qz)) / d
            l3 = 1 - l1 - l2
            inside = (l1 >= -1e-6) & (l2 >= -1e-6) & (l3 >= -1e-6)
            if not inside.any():
                continue
            h = l1 * ay + l2 * by + l3 * qy
            iz, ix = np.nonzero(inside)
            fn(iz // sub + j0, ix // sub + i0, h[inside])

    def raise_floor(iz, ix, h):
        np.maximum.at(floor, (iz, ix), h)

    raster(up_faces(W), raise_floor)
    # Fill small holes in the floor (the gaps between planks): a square with
    # no floor but floor on most sides takes the highest floor beside it.
    for _ in range(2):
        pad = np.pad(floor, 1, constant_values=-np.inf)
        around = [pad[1 + dz:nz + 1 + dz, 1 + dx:nx + 1 + dx] for dz in (-1, 0, 1) for dx in (-1, 0, 1) if dz or dx]
        have = sum(np.isfinite(a).astype(int) for a in around)
        best = np.max(np.stack(around), axis=0)
        hole = ~np.isfinite(floor) & (have >= 5)
        floor[hole] = best[hole]
    # Low things on the floor (rugs, flagstones, a low step) become floor.
    base = floor.copy()

    def step_up(iz, ix, h):
        ok = np.isfinite(base[iz, ix]) & (h > base[iz, ix]) & (h <= base[iz, ix] + min(0.3, R['step']))
        np.maximum.at(floor, (iz[ok], ix[ok]), h[ok])

    raster(up_faces(O), step_up)

    # In the way: any surface between knee and head height above the floor.
    blocked = ~np.isfinite(floor)
    rng = np.random.default_rng(1)
    area = 0.5 * np.linalg.norm(np.cross(O[:, 1] - O[:, 0], O[:, 2] - O[:, 0]), axis=1) if len(O) else np.zeros(0)
    spacing = cell * 0.4
    counts = np.ceil(area / (spacing * spacing)).astype(int) + 3
    for start in range(0, len(O), 20000):
        T = O[start:start + 20000]
        c = counts[start:start + 20000]
        idx = np.repeat(np.arange(len(T)), c)
        u = rng.random((len(idx), 2))
        flip = u.sum(1) > 1
        u[flip] = 1 - u[flip]
        P = T[idx, 0] + u[:, :1] * (T[idx, 1] - T[idx, 0]) + u[:, 1:] * (T[idx, 2] - T[idx, 0])
        P = np.concatenate([P, T.reshape(-1, 3)])   # the corners too
        ix = np.floor((P[:, 0] - x0) / cell).astype(int)
        iz = np.floor((P[:, 2] - z0) / cell).astype(int)
        ok = (ix >= 0) & (ix < nx) & (iz >= 0) & (iz < nz)
        ix, iz, y = ix[ok], iz[ok], P[ok, 1]
        f = floor[iz, ix]
        hit = np.isfinite(f) & (y > f + KNEE) & (y < f + HEAD)
        blocked[iz[hit], ix[hit]] = True

    out = np.where(np.isfinite(floor), floor, np.nan).astype('<f4')
    with open(out_path, 'wb') as fh:
        fh.write(b'GHF1' + struct.pack('<iiffff', nx, nz, x0, z0, cell, R['step']))
        fh.write(out.tobytes())
        fh.write(blocked.astype(np.uint8).tobytes())

    markers = ['# Markers (empties) in %s, in engine coordinates (y up, metres).' % os.path.basename(blend_path),
               '# Made by tools/blend_heightfield.py, for placing things in the level file.', '']
    for name, b in sorted(objects.items()):
        if bl.get('Object', b['off'], 'type') == 0:
            p = to_engine(world(b)[:3, 3])
            markers.append('marker %-20s %8.2f %7.2f %8.2f' % (name, p[0], p[1], p[2]))
    mpath = os.path.join(os.path.dirname(os.path.abspath(out_path)), 'markers.txt')
    open(mpath, 'w').write('\n'.join(markers) + '\n')
    walkable = np.isfinite(floor) & ~blocked
    print('%s: %d x %d squares of %.2f m (%.0f x %.0f m), %d walkable (%.0f m2), floor %.2f to %.2f m; %s' % (
        out_path, nx, nz, cell, nx * cell, nz * cell, walkable.sum(), walkable.sum() * cell * cell,
        np.nanmin(out), np.nanmax(out), mpath))
    return floor, blocked, (x0, z0, cell)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
