# Minimal reader for uncompressed .blend files (Blender 4.x, 64-bit little endian).
import struct, sys
from collections import defaultdict

class Blend:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        d = self.data
        assert d[:7] == b'BLENDER'
        self.ptr = 8 if d[7:8] == b'-' else 4
        self.le = d[8:9] == b'v'
        self.version = d[9:12]
        e = '<' if self.le else '>'
        self.e = e
        off = 12
        self.blocks = []
        P = 'Q' if self.ptr == 8 else 'I'
        hdr = struct.Struct(e + '4si' + P + 'ii')
        while off < len(d):
            code, size, old, sdna, count = hdr.unpack_from(d, off)
            off += hdr.size
            self.blocks.append(dict(code=code.rstrip(b'\0').decode('latin1'), size=size, old=old,
                                    sdna=sdna, count=count, off=off))
            off += size
            if code == b'ENDB': break
        self.byptr = {b['old']: b for b in self.blocks}
        self.parse_dna()

    def parse_dna(self):
        b = next(b for b in self.blocks if b['code'] == 'DNA1')
        d = self.data; o = b['off']; e = self.e
        start = o
        def align(o): return start + ((o - start + 3) & ~3)
        assert d[o:o+4] == b'SDNA'; o += 4
        assert d[o:o+4] == b'NAME'; o += 4
        n = struct.unpack_from(e+'i', d, o)[0]; o += 4
        names = []
        for _ in range(n):
            end = d.index(b'\0', o); names.append(d[o:end].decode()); o = end + 1
        o = align(o)
        assert d[o:o+4] == b'TYPE'; o += 4
        n = struct.unpack_from(e+'i', d, o)[0]; o += 4
        types = []
        for _ in range(n):
            end = d.index(b'\0', o); types.append(d[o:end].decode()); o = end + 1
        o = align(o)
        assert d[o:o+4] == b'TLEN'; o += 4
        tlen = list(struct.unpack_from(e+'%dh' % len(types), d, o)); o += 2*len(types)
        o = align(o)
        assert d[o:o+4] == b'STRC'; o += 4
        n = struct.unpack_from(e+'i', d, o)[0]; o += 4
        structs = []
        for _ in range(n):
            t, nf = struct.unpack_from(e+'hh', d, o); o += 4
            fields = []
            for _ in range(nf):
                ft, fn = struct.unpack_from(e+'hh', d, o); o += 4
                fields.append((types[ft], names[fn]))
            structs.append((types[t], fields))
        self.names, self.types, self.tlen, self.structs = names, types, tlen, structs
        self.struct_index = {s[0]: i for i, s in enumerate(structs)}
        # field layouts
        self.layout = {}
        for si, (sname, fields) in enumerate(structs):
            off = 0; lay = {}
            for ftype, fname in fields:
                size = self.field_size(ftype, fname)
                base = fname.lstrip('*').split('[')[0].replace('(', '').replace(')', '')
                if fname.startswith('(*'): base = fname[2:fname.index(')')]
                lay[base] = (off, ftype, fname, size)
                off += size
            self.layout[sname] = (lay, off)

    def field_size(self, ftype, fname):
        n = 1
        rest = fname
        while '[' in rest:
            a = rest.index('['); b = rest.index(']', a)
            n *= int(rest[a+1:b]); rest = rest[b+1:]
        if fname.startswith('*') or fname.startswith('(*'):
            return self.ptr * n
        return self.tlen[self.types.index(ftype)] * n

    def sname(self, block): return self.structs[block['sdna']][0]

    def get(self, sname, base, field):
        lay, _ = self.layout[sname]
        off, ftype, fname, size = lay[field]
        return self.read(base + off, ftype, fname, size)

    def read(self, at, ftype, fname, size):
        d = self.data; e = self.e
        if fname.startswith('*') or fname.startswith('(*'):
            fmt = 'Q' if self.ptr == 8 else 'I'
            cnt = size // self.ptr
            v = struct.unpack_from(e + fmt * cnt, d, at)
            return v[0] if cnt == 1 else list(v)
        prim = {'char': 'b', 'uchar': 'B', 'short': 'h', 'ushort': 'H', 'int': 'i', 'uint': 'I',
                'float': 'f', 'double': 'd', 'int64_t': 'q', 'uint64_t': 'Q', 'int8_t': 'b',
                'uint8_t': 'B', 'int16_t': 'h', 'uint16_t': 'H', 'int32_t': 'i', 'uint32_t': 'I'}
        if ftype in ('char', 'uchar') and '[' in fname:
            raw = d[at:at+size]; return raw.split(b'\0')[0].decode('utf8', 'replace')
        if ftype in prim:
            cnt = size // struct.calcsize(prim[ftype])
            v = struct.unpack_from(e + prim[ftype] * cnt, d, at)
            return v[0] if cnt == 1 else list(v)
        return at  # nested struct: return its address

    def addr(self, ptr):
        """block offset for a pointer, or None"""
        b = self.byptr.get(ptr)
        return b

    def name(self, b):  # ID name for ID blocks
        s = self.sname(b)
        lay, _ = self.layout[s]
        if 'id' in lay:
            idoff = lay['id'][0]
            return self.get('ID', b['off'] + idoff, 'name')
        return None

    def listbase(self, at):
        first = self.get('ListBase', at, 'first')
        out = []
        p = first
        while p:
            b = self.byptr.get(p)
            if not b: break
            out.append(b)
            s = self.sname(b)
            p = self.get(s, b['off'], 'next')
        return out

if __name__ == '__main__':
    bl = Blend(sys.argv[1])
    print('version', bl.version, 'ptr', bl.ptr)
    cnt = defaultdict(int)
    for b in bl.blocks: cnt[b['code']] += 1
    print({k: v for k, v in cnt.items() if len(k) == 2 or k in ('DATA',)})
    for b in bl.blocks:
        if len(b['code']) == 2 and b['code'] not in ('DNA1',):
            print(b['code'], bl.sname(b), bl.name(b))
