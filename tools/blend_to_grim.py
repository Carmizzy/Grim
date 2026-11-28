"""Converts a floating-parts character or prop from a .blend file into the
engine's formats: a binary .mesh file (one rigid mesh per bone) and the bone
lines of a rig text file.

Usage:
  Grim:    python tools/blend_to_grim.py Grim_Reaper.blend assets/platformer/grim/grim.mesh assets/platformer/grim/bones.txt
  Scythe:  python tools/blend_to_grim.py Grim_Scythe.blend assets/platformer/scythes/grim_scythe.mesh
               assets/platformer/scythes/grim_scythe_bones.txt --up z --forward x
               --origin Socket_Grip_Primary --prefix scythe_ --parent scythe

Options:
  --up AXIS, --forward AXIS  Which Blender axes become the engine's up (+y) and
                             forward (+z). Default z and -y: a character that
                             faces -Y in Blender faces forward in the game.
  --origin OBJECT            An object (usually a socket empty) whose position
                             becomes the origin.
  --prefix TEXT              Put in front of every bone name, so a prop's bones
                             never clash with the character's.
  --parent BONE              Attach the top bones to this existing bone.
  --merge FILE               Fold several armature bones into one engine bone.
                             One line each: TARGET SOURCE SOURCE ... (the
                             first source's head is the target's pivot).
                             Bones not named keep their own names.
  --overlap W                For a skinned (bent) body: a triangle also rides
                             on every bone weighted at least W at one of its
                             corners, so the pieces overlap at the joints and
                             no crack opens when a joint bends.
Empties parented to a bone whose names start with "Socket" (or end with
"_Socket") are written as bones too, so hand positions can be looked up.

Requirements on the .blend (the Grim model meets them):
  * Blender 4.x, saved uncompressed.
  * One armature. Every character piece is a mesh with an Armature modifier
    whose vertices all belong to a single vertex group named after a bone.
  * Colours come from each material's Viewport Display colour.

Axes: Blender is Z-up and the character faces -Y. The engine is Y-up and a
character faces +Z, so (x, y, z) in Blender becomes (x, z, -y).

.mesh layout (little endian; tools/make_lods.py then rewrites it as version 2,
adding lighter copies for drawing far away):
  char[4] "GMSH", uint32 version=1, uint32 partCount
  per part: uint16 nameLength, name bytes, uint32 vertexCount,
            vertexCount * (float px,py,pz, float nx,ny,nz, uint8 r,g,b,a)
  Colours are sRGB. Alpha 255 is a normal lit surface; alpha 250 marks a
  glowing surface (the eye flames) that is drawn without shading.
  Vertices form triangles in groups of three (counter-clockwise from outside).
  Positions are relative to the bone's head in the rest pose.
"""
import math
import struct
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, __import__('os').path.dirname(__file__))
from blendfile import Blend

SKIP = {'REFERENCE_Approved_TPose', 'Studio_Ground'}


AXES = {'x': (1, 0, 0), '-x': (-1, 0, 0), 'y': (0, 1, 0), '-y': (0, -1, 0), 'z': (0, 0, 1), '-z': (0, 0, -1)}


def make_axes(up, forward):
    ey, ez = np.array(AXES[up], float), np.array(AXES[forward], float)
    if abs(np.dot(ey, ez)) > 0.5:
        raise SystemExit('--up and --forward must be different axes')
    return np.stack([np.cross(ey, ez), ey, ez])  # rows: Blender directions of engine x, y, z


ENGINE_AXES = make_axes('z', '-y')


def to_engine(v):  # Blender coordinates -> engine coordinates, works on (..., 3) arrays
    v = np.asarray(v, dtype=np.float64)
    return v @ ENGINE_AXES.T


def linear_to_srgb(c):
    c = max(0.0, min(1.0, c))
    return 12.92 * c if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055


class Reader:
    def __init__(self, path):
        self.bl = Blend(path)
        self.ptr = {}
        for b in self.bl.blocks:
            self.ptr.setdefault(b['old'], b)

    def block(self, p):
        return self.ptr.get(p)

    def listbase(self, at):
        bl = self.bl
        out, p = [], bl.get('ListBase', at, 'first')
        while p:
            b = self.block(p)
            if not b:
                break
            out.append(b)
            p = struct.unpack_from('<Q', bl.data, b['off'])[0]  # 'next' is always first
        return out

    def field_at(self, sname, base, field):
        return base + self.bl.layout[sname][0][field][0]

    def layers(self, cd_at):
        bl = self.bl
        lp = bl.get('CustomData', cd_at, 'layers')
        tot = bl.get('CustomData', cd_at, 'totlayer')
        b = self.block(lp)
        out = {}
        if not b:
            return out
        size = bl.layout['CustomDataLayer'][1]
        for i in range(tot):
            o = b['off'] + i * size
            name = bl.get('CustomDataLayer', o, 'name')
            out[name or '<%d>' % bl.get('CustomDataLayer', o, 'type')] = bl.get('CustomDataLayer', o, 'data')
        return out

    def array(self, p, dtype, count, width=1):
        b = self.block(p)
        if not b:
            return None
        a = np.frombuffer(self.bl.data, dtype=dtype, count=count * width, offset=b['off'])
        return a.reshape(count, width) if width > 1 else a


def euler_xyz(r):
    x, y, z = r
    cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return rz @ ry @ rx


def quat(q):
    w, x, y, z = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def local_matrix(bl, o):
    m = np.eye(4)
    rotmode = bl.get('Object', o, 'rotmode')
    r = quat(bl.get('Object', o, 'quat')) if rotmode == 0 else euler_xyz(bl.get('Object', o, 'rot'))
    if rotmode not in (0, 1):
        raise SystemExit('unsupported rotation mode %d' % rotmode)
    m[:3, :3] = r @ np.diag(bl.get('Object', o, 'size'))
    m[:3, 3] = bl.get('Object', o, 'loc')
    return m


def object_triangles(rd, me, m, maptr, origin, scale=1.0, glow_words=('flame',), vcol_words=()):
    """Reads one mesh, placed by world matrix m, as engine-space triangles.
    Returns (vertices (3N,3), normals (3N,3), colours (3N,4), corner indices (N,3)).
    Materials whose names contain one of glow_words are marked as glowing.
    Faces whose material name contains one of vcol_words take their colour
    from the mesh's painted colour attribute (per corner) instead."""
    bl = rd.bl
    mo = me['off']
    nv = bl.get('Mesh', mo, 'totvert')
    npoly = bl.get('Mesh', mo, 'totpoly')
    nloop = bl.get('Mesh', mo, 'totloop')
    vl = rd.layers(rd.field_at('Mesh', mo, 'vdata'))
    ll = rd.layers(rd.field_at('Mesh', mo, 'ldata'))
    pl = rd.layers(rd.field_at('Mesh', mo, 'pdata'))
    pos = rd.array(vl['position'], '<f4', nv, 3).astype(np.float64)
    corner = rd.array(ll['.corner_vert'], '<i4', nloop)
    offs = rd.array(bl.get('Mesh', mo, 'poly_offset_indices'), '<i4', npoly + 1)
    matidx = rd.array(pl['material_index'], '<i4', npoly) if 'material_index' in pl else np.zeros(npoly, int)
    sharp = rd.array(pl['sharp_face'], 'u1', npoly) if 'sharp_face' in pl else np.zeros(npoly, np.uint8)

    totcol = bl.get('Mesh', mo, 'totcol')
    mats, use_vcol = [], []
    mp = bl.get('Mesh', mo, 'mat')
    mb = rd.block(mp)
    for i in range(totcol):
        p = struct.unpack_from('<Q', bl.data, mb['off'] + 8 * i)[0] if mb else 0
        ma = maptr.get(p)
        if ma:
            c = [bl.get('Material', ma['off'], k) for k in 'rgb']
            glow = any(w in bl.name(ma).lower() for w in glow_words)
            mats.append(tuple(int(round(linear_to_srgb(x) * 255)) for x in c) + (250 if glow else 255,))
            use_vcol.append(any(w in bl.name(ma).lower() for w in vcol_words))
        else:
            mats.append((200, 200, 200, 255))
            use_vcol.append(False)
    if not mats:
        mats, use_vcol = [(200, 200, 200, 255)], [False]
    vcol = None
    if any(use_vcol):
        # A painted colour attribute on the face corners: float (type 47) or byte (17).
        cd = rd.field_at('Mesh', mo, 'ldata')
        lb = rd.block(bl.get('CustomData', cd, 'layers'))
        size = bl.layout['CustomDataLayer'][1]
        for i in range(bl.get('CustomData', cd, 'totlayer') if lb else 0):
            o = lb['off'] + i * size
            t = bl.get('CustomDataLayer', o, 'type')
            if t in (17, 47):
                db = rd.block(bl.get('CustomDataLayer', o, 'data'))
                if t == 47:
                    lin = np.frombuffer(bl.data, dtype='<f4', count=nloop * 4, offset=db['off']).reshape(-1, 4)[:, :3]
                    vcol = np.array([[linear_to_srgb(x) * 255 for x in c] for c in lin])
                else:
                    vcol = np.frombuffer(bl.data, dtype='u1', count=nloop * 4, offset=db['off']).reshape(-1, 4)[:, :3].astype(float)
                break

    wpos = (m[:3, :3] @ pos.T).T + m[:3, 3]
    epos = to_engine(wpos - origin) * scale
    flip = np.linalg.det(m[:3, :3]) < 0

    # Triangulate (fan), compute face and smooth vertex normals.
    tris, tri_poly, tri_corners = [], [], []
    for f in range(npoly):
        a, z = offs[f], offs[f + 1]
        idx = corner[a:z]
        for k in range(1, len(idx) - 1):
            if flip:
                t, c = (idx[0], idx[k + 1], idx[k]), (a, a + k + 1, a + k)
            else:
                t, c = (idx[0], idx[k], idx[k + 1]), (a, a + k, a + k + 1)
            tris.append(t)
            tri_corners.append(c)
            tri_poly.append(f)
    tris = np.array(tris, dtype=np.int64)
    tri_poly = np.array(tri_poly, dtype=np.int64)
    # Blender is counter-clockwise; the Blender->engine axis swap is a
    # proper rotation, so winding stays counter-clockwise.
    p0, p1, p2 = epos[tris[:, 0]], epos[tris[:, 1]], epos[tris[:, 2]]
    fn = np.cross(p1 - p0, p2 - p0)  # area-weighted (positions not yet relative to a bone)
    vn = np.zeros_like(epos)
    for k in range(3):
        np.add.at(vn, tris[:, k], fn)

    def unit(a):
        ln = np.linalg.norm(a, axis=-1, keepdims=True)
        return a / np.where(ln < 1e-12, 1, ln)
    fn_u, vn_u = unit(fn), unit(vn)
    tri_sharp = sharp[tri_poly].astype(bool)
    verts = epos[tris].reshape(-1, 3)
    norms = np.where(tri_sharp[:, None, None], fn_u[:, None, :], vn_u[tris]).reshape(-1, 3)
    cols = np.array([mats[min(max(int(matidx[f]), 0), len(mats) - 1)] for f in tri_poly], dtype=np.uint8)
    cols = np.repeat(cols, 3, axis=0)
    if vcol is not None:
        tri_corners = np.array(tri_corners, dtype=np.int64)
        for t, f in enumerate(tri_poly):
            mi = min(max(int(matidx[f]), 0), len(mats) - 1)
            if use_vcol[mi]:
                for k in range(3):
                    cols[t * 3 + k, :3] = np.clip(np.round(vcol[tri_corners[t, k]]), 0, 255)
    return verts, norms, cols, tris


def main(blend_path, mesh_path, bones_path, origin_name=None, prefix='', attach=None, merge_path=None, overlap=None):
    rd = Reader(blend_path)
    bl = rd.bl
    objects = {bl.name(b)[2:]: b for b in bl.blocks if b['code'] == 'OB'}
    obptr = {b['old']: b for b in objects.values()}
    meptr = {b['old']: b for b in bl.blocks if b['code'] == 'ME'}
    maptr = {b['old']: b for b in bl.blocks if b['code'] == 'MA'}

    arm = next(b for b in bl.blocks if b['code'] == 'AR')

    def bone_block(name):
        def walk(lb):
            for b in rd.listbase(lb):
                if bl.get('Bone', b['off'], 'name') == name:
                    return b
                found = walk(rd.field_at('Bone', b['off'], 'childbase'))
                if found:
                    return found
        return walk(rd.field_at('bArmature', arm['off'], 'bonebase'))

    def world(b):
        o = b['off']
        m = local_matrix(bl, o)
        parent = obptr.get(bl.get('Object', o, 'parent'))
        if parent:
            pinv = np.array(bl.get('Object', o, 'parentinv')).reshape(4, 4).T
            pm = world(parent)
            if bl.get('Object', o, 'partype') == 7:  # parented to a bone: sits at the bone's tail
                bb = bone_block(bl.get('Object', o, 'parsubstr'))
                bm = np.array(bl.get('Bone', bb['off'], 'arm_mat')).reshape(4, 4).T
                bm[:3, 3] += bm[:3, 1] * bl.get('Bone', bb['off'], 'length')
                pm = pm @ bm
            m = pm @ pinv @ m
        return m

    origin = np.zeros(3)
    if origin_name:
        if origin_name not in objects:
            raise SystemExit('no object named %s' % origin_name)
        origin = world(objects[origin_name])[:3, 3]

    # --- Bones (armature space).
    rig_ob = next(b for b in objects.values() if bl.get('Object', b['off'], 'data') == arm['old'])
    rig_world = world(rig_ob)
    bones = []  # (name, parent, head)

    def walk(lb_at, parent):
        for b in rd.listbase(lb_at):
            o = b['off']
            name = bl.get('Bone', o, 'name')
            head = (rig_world @ np.array(list(bl.get('Bone', o, 'arm_head')) + [1.0]))[:3]
            bones.append((name, parent, to_engine(head - origin)))
            walk(rd.field_at('Bone', o, 'childbase'), name)
    walk(rd.field_at('bArmature', arm['off'], 'bonebase'), None)
    head_of = {n: h for n, _, h in bones}

    # --- Merging bones (--merge): which engine bone each armature bone becomes.
    target = {n: n for n, _, _ in bones}
    if merge_path:
        firsts = {}
        for line in open(merge_path):
            t = line.split('#')[0].split()
            if len(t) >= 2:
                for src in t[1:]:
                    if src not in target:
                        raise SystemExit('%s: no bone %s in the armature' % (merge_path, src))
                    target[src] = t[0]
                firsts[t[0]] = t[1]
        parent_of = {n: p for n, p, _ in bones}
        merged, seen = [], set()
        for n, _, _ in bones:
            tn = target[n]
            if tn in seen:
                continue
            seen.add(tn)
            first = firsts.get(tn, n)
            p = parent_of[first]
            while p is not None and target[p] == tn:
                p = parent_of[p]
            merged.append((tn, target[p] if p is not None else None, head_of[first]))
        # Parents must come before children.
        order, placed = [], set()
        while len(order) < len(merged):
            for b in merged:
                if b[0] not in placed and (b[1] is None or b[1] in placed):
                    order.append(b)
                    placed.add(b[0])
        bones = order
        head_of = {n: h for n, _, h in bones}

    # --- Meshes, grouped by the bone they follow.
    parts = defaultdict(list)
    stats = defaultdict(int)
    for name, b in sorted(objects.items()):
        o = b['off']
        if name in SKIP or name.startswith(('STUDIO', 'REFERENCE')) or bl.get('Object', o, 'type') != 1:  # 1 = mesh
            continue
        me = meptr.get(bl.get('Object', o, 'data'))
        if not me:
            continue
        mo = me['off']
        groups = [bl.get('bDeformGroup', g['off'], 'name')
                  for g in rd.listbase(rd.field_at('Mesh', mo, 'vertex_group_names'))]
        if not groups or any(g not in target for g in groups):
            print('skipping %s: vertex groups %s' % (name, groups))
            continue
        # Which bone each vertex follows: its most heavily weighted group.
        nv = bl.get('Mesh', mo, 'totvert')
        vl = rd.layers(rd.field_at('Mesh', mo, 'vdata'))
        vgroup = np.zeros(nv, dtype=np.int64)
        strong = [set() for _ in range(nv)]   # engine bones weighted >= overlap, per vertex
        tg = [target[g] for g in groups]      # engine bone of each group
        if len(groups) > 1:
            dv = rd.block(vl['<2>'])  # CD_MDEFORMVERT
            for v in range(nv):
                dw, tot = struct.unpack_from('<Qi', bl.data, dv['off'] + 16 * v)
                wb = rd.block(dw)
                best, bw = 0, -1.0
                for k in range(tot if wb else 0):
                    g, w = struct.unpack_from('<If', bl.data, wb['off'] + 8 * k)
                    if w > bw:
                        best, bw = g, w
                    if overlap is not None and w >= overlap and g < len(tg):
                        strong[v].add(tg[g])
                vgroup[v] = best

        verts, norms, cols, tris = object_triangles(rd, me, world(b), maptr, origin)
        # A triangle follows the bone of its first corner (and, with
        # --overlap, every bone strongly weighted at one of its corners).
        on = defaultdict(list)
        for ti, corners in enumerate(tris):
            bset = {tg[vgroup[corners[0]]]}
            if overlap is not None:
                for c in corners:
                    bset |= strong[c]
            for bone in bset:
                on[bone].append(ti)
        for bone, ids in on.items():
            sel = np.zeros(len(tris), dtype=bool)
            sel[ids] = True
            sel = np.repeat(sel, 3)
            parts[bone].append(((verts[sel] - head_of[bone]).astype(np.float32),
                                norms[sel].astype(np.float32), cols[sel]))
        stats['objects'] += 1
        stats['triangles'] += len(tris)

    # --- Sockets: empties on bones whose names start with "Socket".
    sockets = []
    for name, b in sorted(objects.items()):
        o = b['off']
        if (name.startswith('Socket') or name.endswith('_Socket')) and bl.get('Object', o, 'type') == 0 \
                and bl.get('Object', o, 'partype') == 7:
            bone = target.get(bl.get('Object', o, 'parsubstr'), bl.get('Object', o, 'parsubstr'))
            sockets.append((name, bone, to_engine(world(b)[:3, 3] - origin)))

    # --- Write the mesh file.
    with open(mesh_path, 'wb') as f:
        f.write(b'GMSH' + struct.pack('<II', 1, len(parts)))
        for bone in [n for n, _, _ in bones if n in parts]:
            v = np.concatenate([p[0] for p in parts[bone]])
            n = np.concatenate([p[1] for p in parts[bone]])
            c = np.concatenate([p[2] for p in parts[bone]])
            nb = (prefix + bone).encode()
            f.write(struct.pack('<H', len(nb)) + nb + struct.pack('<I', len(v)))
            rec = np.zeros(len(v), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('c', 'u1', 4)])
            rec['p'], rec['n'] = v, n
            rec['c'] = c
            f.write(rec.tobytes())

    # --- Write the bone lines for the rig file.
    with open(bones_path, 'w') as f:
        f.write('# Generated by tools/blend_to_grim.py from %s. Do not edit by hand:\n' % blend_path.split('/')[-1])
        f.write('# re-run the converter instead.\n#    name  position (relative to parent)  parent\n')
        for name, parent, head in bones:
            rel = head - (head_of[parent] if parent else 0)
            line = 'bone %-12s %8.4f %8.4f %8.4f' % (prefix + name, rel[0], rel[1], rel[2])
            if parent or attach:
                line += '   parent %s' % (prefix + parent if parent else attach)
            f.write(line + '\n')
        for name, bone, pos in sockets:
            rel = pos - head_of[bone]
            f.write('bone %-12s %8.4f %8.4f %8.4f   parent %s\n' % (prefix + name, rel[0], rel[1], rel[2], prefix + bone))

    import make_lods
    make_lods.make(mesh_path)   # lighter copies for drawing far away

    allv = np.concatenate([np.concatenate([p[0] for p in ps]) + head_of[b] for b, ps in parts.items()])
    print('%d objects, %d triangles on %d bones, %d sockets' % (stats['objects'], stats['triangles'], len(parts), len(sockets)))
    print('bounds min %s max %s' % (allv.min(0).round(3), allv.max(0).round(3)))


if __name__ == '__main__':
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('blend')
    ap.add_argument('mesh')
    ap.add_argument('bones')
    ap.add_argument('--up', default='z', choices=AXES)
    ap.add_argument('--forward', default='-y', choices=AXES)
    ap.add_argument('--origin')
    ap.add_argument('--prefix', default='')
    ap.add_argument('--parent')
    ap.add_argument('--merge')
    ap.add_argument('--overlap', type=float)
    a = ap.parse_args()
    ENGINE_AXES = make_axes(a.up, a.forward)
    main(a.blend, a.mesh, a.bones, a.origin, a.prefix, a.parent, a.merge, a.overlap)
