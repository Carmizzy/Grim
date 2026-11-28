"""Converts a character made of separate mesh objects with no armature (like
Hara) into the engine's .mesh file and rig bone lines, following a rules file
that says which objects ride on which bone.

Usage:
  python tools/parts_to_grim.py Hara.blend tools/hara_parts.txt \
      assets/platformer/hara/hara.mesh assets/platformer/hara/bones.txt

Rules file, one line each, # for comments:
  origin OBJECT                 this object's position becomes the origin
  scale S                       scale the whole model (applied after origin)
  prefix TEXT                   put in front of every bone name
  glow WORD WORD ...            materials whose names contain a word glow
  vertex_colors WORD ...        materials whose names contain a word take the
                                mesh's painted colours instead of their own
  skip PATTERN ...              objects to leave out
  bone NAME PARENT PIVOT PATTERN ...
      PARENT is another bone or "-" for the top bone. PIVOT is an object name
      (its mesh's centre, or an empty's position) or x,y,z in Blender
      coordinates. Objects whose names match a PATTERN (* and ? wildcards)
      ride on the bone; the first bone that matches wins.
  socket NAME BONE OBJECT       a point to look up in game (an empty's position,
                                or x,y,z in Blender coordinates)
  lods off                      no lighter copies for far away (for a map, which
                                is always near the camera somewhere)
  split NAME OVERLAP BONE POINT NORMAL BONE POINT NORMAL BONE ...
      Cuts space into regions with planes, for one mesh that must bend in
      several places (a torso and neck, a curled tail). POINT and NORMAL are
      x,y,z in Blender coordinates; a point on the NORMAL's side of a plane is
      past it. A point belongs to the bone before the first plane it is not
      past. OVERLAP (metres): triangles that near a cut ride on both bones, so
      the joint overlaps when it bends instead of opening a crack.
  cut NAME PATTERN ...          objects cut triangle by triangle by NAME's planes
  place NAME PATTERN ...        objects put whole on the bone of the region
                                their centre is in (small pieces: spikes, decals)
      cut and place lines win over bone lines.

Every mesh object must match a bone or a skip line, so new pieces in the
.blend are never silently lost. Axes are as in blend_to_grim.py: Blender Z-up
facing -Y becomes the engine's Y-up facing +Z.
"""
import fnmatch
import struct
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, __import__('os').path.dirname(__file__))
from blend_to_grim import Reader, local_matrix, object_triangles, to_engine


def read_rules(path):
    rules = {'lods': True, 'origin': None, 'scale': 1.0, 'prefix': '', 'glow': ['flame'], 'vcol': [], 'skip': [], 'bones': [], 'sockets': [], 'splits': {}, 'cuts': []}
    for n, line in enumerate(open(path), 1):
        t = line.split('#')[0].split()
        if not t:
            continue
        k = t[0]
        if k == 'origin':
            rules['origin'] = t[1]
        elif k == 'scale':
            rules['scale'] = float(t[1])
        elif k == 'lods':
            rules['lods'] = t[1].lower() not in ('off', 'no', '0')
        elif k == 'prefix':
            rules['prefix'] = t[1]
        elif k == 'glow':
            rules['glow'] = [w.lower() for w in t[1:]]
        elif k == 'vertex_colors':
            rules['vcol'] = [w.lower() for w in t[1:]]
        elif k == 'skip':
            rules['skip'] += t[1:]
        elif k == 'bone' and len(t) >= 5:
            rules['bones'].append((t[1], None if t[2] == '-' else t[2], t[3], t[4:]))
        elif k == 'split' and len(t) >= 6 and (len(t) - 4) % 3 == 0:
            bones = t[3::3]
            planes = [(t[i], t[i + 1]) for i in range(4, len(t), 3)]
            rules['splits'][t[1]] = (float(t[2]), bones, planes)
        elif k in ('cut', 'place') and len(t) >= 3:
            rules['cuts'].append((k, t[1], t[2:]))
        elif k == 'socket' and len(t) == 4:
            rules['sockets'].append((t[1], t[2], t[3]))
        else:
            raise SystemExit('%s:%d: cannot read "%s"' % (path, n, line.strip()))
    return rules


def main(blend_path, rules_path, mesh_path, bones_path):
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
            if bl.get('Object', o, 'partype') != 0:
                raise SystemExit('%s is parented to a bone or vertex: not supported here' % bl.name(b)[2:])
            pinv = np.array(bl.get('Object', o, 'parentinv')).reshape(4, 4).T
            m = world(parent) @ pinv @ m
        return m

    def is_mesh(b):
        return bl.get('Object', b['off'], 'type') == 1 and meptr.get(bl.get('Object', b['off'], 'data'))

    tri_cache = {}

    def triangles(name):
        if name not in tri_cache:
            b = objects[name]
            me = meptr[bl.get('Object', b['off'], 'data')]
            tri_cache[name] = object_triangles(rd, me, world(b), maptr, origin, scale, R['glow'], R['vcol'])
        return tri_cache[name]

    origin = np.zeros(3)
    scale = R['scale']
    if R['origin']:
        if R['origin'] not in objects:
            raise SystemExit('no object named %s' % R['origin'])
        origin = world(objects[R['origin']])[:3, 3]

    def pivot(spec):
        if spec in objects:
            b = objects[spec]
            if is_mesh(b):
                v = triangles(spec)[0]
                return (v.min(0) + v.max(0)) * 0.5
            return to_engine(world(b)[:3, 3] - origin) * scale
        try:
            xyz = np.array([float(x) for x in spec.split(',')])
        except ValueError:
            raise SystemExit('pivot %s is neither an object nor x,y,z' % spec)
        return to_engine(xyz - origin) * scale

    names = [n for n, _, _, _ in R['bones']]
    head_of = {}
    for name, parent, piv, _ in R['bones']:
        if parent and parent not in names[:names.index(name)]:
            raise SystemExit('bone %s: parent %s must be listed before it' % (name, parent))
        head_of[name] = pivot(piv)

    def vec(spec, point):
        xyz = np.array([float(x) for x in spec.split(',')])
        return to_engine(xyz - origin) * scale if point else to_engine(xyz)

    splits = {}
    for sname, (overlap, sbones, planes) in R['splits'].items():
        for bn in sbones:
            if bn not in names:
                raise SystemExit('split %s: no bone %s' % (sname, bn))
        pl = []
        for pt, nm in planes:
            nrm = vec(nm, False)
            pl.append((vec(pt, True), nrm / np.linalg.norm(nrm)))
        splits[sname] = (overlap * scale, sbones, pl)
    for _, sname, _ in R['cuts']:
        if sname not in splits:
            raise SystemExit('no split named %s' % sname)

    def regions(points, sname):
        # Each point's region, plus a neighbouring region when it is within
        # the overlap of the plane between them (-1: none).
        overlap, sbones, pl = splits[sname]
        d = np.stack([(points - p) @ nrm for p, nrm in pl], 1) if pl else np.zeros((len(points), 0))
        past = d > 0
        r = np.where(past.all(1), len(pl), np.argmin(past, 1))
        also = np.full(len(points), -1)
        for i in range(len(points)):
            ri = r[i]
            if ri < len(pl) and -d[i, ri] < overlap:
                also[i] = ri + 1
            elif ri > 0 and d[i, ri - 1] < overlap:
                also[i] = ri - 1
        return r, also

    # --- Each mesh object onto its bone.
    parts = defaultdict(list)
    tri_count = 0
    unmatched = []
    for oname, b in sorted(objects.items()):
        if not is_mesh(b) or any(fnmatch.fnmatchcase(oname, p) for p in R['skip']):
            continue
        rule = next(((k, sn) for k, sn, pats in R['cuts'] if any(fnmatch.fnmatchcase(oname, p) for p in pats)), None)
        if rule:
            kind, sname = rule
            sbones = splits[sname][1]
            v, nrm, col, tris = triangles(oname)
            tri_count += len(tris)
            if kind == 'place':
                r, _ = regions(((v.min(0) + v.max(0)) * 0.5)[None], sname)
                bone = sbones[r[0]]
                parts[bone].append(((v - head_of[bone]).astype(np.float32), nrm.astype(np.float32), col))
                continue
            nt = len(v) // 3
            r, also = regions(v.reshape(nt, 3, 3).mean(1), sname)
            for i, bone in enumerate(sbones):
                pick = (r == i) | (also == i)
                if not pick.any():
                    continue
                sel = np.repeat(pick, 3)
                parts[bone].append(((v[sel] - head_of[bone]).astype(np.float32), nrm[sel].astype(np.float32), col[sel]))
            continue
        bone = next((n for n, _, _, pats in R['bones'] if any(fnmatch.fnmatchcase(oname, p) for p in pats)), None)
        if bone is None:
            unmatched.append(oname)
            continue
        v, nrm, col, tris = triangles(oname)
        parts[bone].append(((v - head_of[bone]).astype(np.float32), nrm.astype(np.float32), col))
        tri_count += len(tris)
    if unmatched:
        raise SystemExit('these objects match no bone or skip line: ' + ', '.join(unmatched))

    pre = R['prefix']
    with open(mesh_path, 'wb') as f:
        f.write(b'GMSH' + struct.pack('<II', 1, len(parts)))
        for bone in [n for n in names if n in parts]:
            v = np.concatenate([p[0] for p in parts[bone]])
            n = np.concatenate([p[1] for p in parts[bone]])
            c = np.concatenate([p[2] for p in parts[bone]])
            nb = (pre + bone).encode()
            f.write(struct.pack('<H', len(nb)) + nb + struct.pack('<I', len(v)))
            rec = np.zeros(len(v), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('c', 'u1', 4)])
            rec['p'], rec['n'], rec['c'] = v, n, c
            f.write(rec.tobytes())

    with open(bones_path, 'w') as f:
        f.write('# Generated by tools/parts_to_grim.py from %s and %s.\n' % (blend_path.split('/')[-1], rules_path.split('/')[-1]))
        f.write('# Do not edit by hand: change the rules and re-run the converter.\n')
        for name, parent, _, _ in R['bones']:
            rel = head_of[name] - (head_of[parent] if parent else 0)
            line = 'bone %-18s %8.4f %8.4f %8.4f' % (pre + name, rel[0], rel[1], rel[2])
            if parent:
                line += '   parent %s' % (pre + parent)
            f.write(line + '\n')
        for name, bone, obj in R['sockets']:
            rel = pivot(obj) - head_of[bone]
            f.write('bone %-18s %8.4f %8.4f %8.4f   parent %s\n' % (pre + name, rel[0], rel[1], rel[2], pre + bone))

    if R['lods']:
        import make_lods
        make_lods.make(mesh_path)   # lighter copies for drawing far away

    allv = np.concatenate([np.concatenate([p[0] for p in ps]) + head_of[b] for b, ps in parts.items()])
    print('%d triangles on %d bones, %d sockets' % (tri_count, len(parts), len(R['sockets'])))
    print('bounds min %s max %s' % (allv.min(0).round(3), allv.max(0).round(3)))


if __name__ == '__main__':
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
