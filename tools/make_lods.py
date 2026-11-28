"""Adds lighter copies of a model (levels of detail) to a .mesh file, for the
game to draw when the model is far enough away that the lost detail is
smaller than a pixel.

    python tools/make_lods.py assets/platformer/grim/grim.mesh [more.mesh ...]

The converters (blend_to_grim.py, parts_to_grim.py) run this themselves, so
it is only needed by hand for a .mesh made some other way. Running it again
on a file that already has levels rebuilds them.

How a level is made: every corner is snapped to a grid of the level's cell
size (in the mesh's units) and moved to the average of the corners in its
cell; triangles that collapse are dropped, and duplicates are drawn once.
Each corner keeps its own normal and colour, so colours and glow stay as
they were. A part too small to simplify at a level is kept whole.

.mesh version 2 (little endian):
  char[4] "GMSH", uint32 version=2, uint32 partCount, parts (as version 1)
  uint32 levelCount, then per level: float cell, uint32 partCount, parts
  Every level lists the same parts in the same order as the full model.
"""
import struct
import sys

import numpy as np

CELLS = (0.003, 0.006, 0.012, 0.024, 0.048)
REC = np.dtype([('p', '<f4', 3), ('n', '<f4', 3), ('c', 'u1', 4)])


def read_parts(d, o, count):
    parts = []
    for _ in range(count):
        ln = struct.unpack_from('<H', d, o)[0]
        name = d[o + 2:o + 2 + ln]
        o += 2 + ln
        vc = struct.unpack_from('<I', d, o)[0]
        o += 4
        parts.append((name, np.frombuffer(d, dtype=REC, count=vc, offset=o).copy()))
        o += vc * REC.itemsize
    return parts, o


def write_parts(f, parts):
    for name, rec in parts:
        f.write(struct.pack('<H', len(name)) + name + struct.pack('<I', len(rec)))
        f.write(rec.tobytes())


def simplify(rec, cell):
    n = len(rec) - len(rec) % 3
    if n < 3:
        return rec
    p = rec['p'][:n].astype(np.float64)
    q = np.floor(p / cell).astype(np.int64)
    keys, inverse = np.unique(q, axis=0, return_inverse=True)
    inverse = inverse.reshape(-1)
    count = np.bincount(inverse).astype(np.float64)
    avg = np.stack([np.bincount(inverse, weights=p[:, k]) / count for k in range(3)], axis=1)
    tri = inverse.reshape(-1, 3)
    keep = (tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])
    # Drop repeats of the same triangle (the same corners in the same turning order).
    rot = np.argmin(tri, axis=1)
    canon = np.stack([np.take_along_axis(tri, ((rot + k) % 3)[:, None], axis=1)[:, 0] for k in range(3)], axis=1)
    idx = np.nonzero(keep)[0]
    if len(idx) == 0:
        return rec
    _, first = np.unique(canon[idx], axis=0, return_index=True)
    idx = np.sort(idx[first])
    corners = (idx[:, None] * 3 + np.arange(3)[None, :]).reshape(-1)
    out = rec[corners].copy()
    out['p'] = avg[inverse[corners]].astype(np.float32)
    return out


def make(path):
    d = open(path, 'rb').read()
    if d[:4] != b'GMSH':
        raise SystemExit('%s is not a .mesh file' % path)
    version, count = struct.unpack_from('<II', d, 4)
    if version not in (1, 2):
        raise SystemExit('%s: unknown .mesh version %d' % (path, version))
    parts, _ = read_parts(d, 12, count)
    with open(path, 'wb') as f:
        f.write(b'GMSH' + struct.pack('<II', 2, len(parts)))
        write_parts(f, parts)
        f.write(struct.pack('<I', len(CELLS)))
        total = sum(len(r) for _, r in parts) // 3
        report = []
        for cell in CELLS:
            level = [(name, simplify(rec, cell)) for name, rec in parts]
            f.write(struct.pack('<fI', cell, len(level)))
            write_parts(f, level)
            report.append('%g: %d%%' % (cell, round(100 * sum(len(r) for _, r in level) / 3 / max(1, total))))
    print('%s: %d triangles; levels %s' % (path, total, ', '.join(report)))


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    for p in sys.argv[1:]:
        make(p)
