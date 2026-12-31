import struct,sys,glob,os
def rd(path):
    d=open(path,'rb').read(); at=4
    ver=struct.unpack_from('<I',d,at)[0]; at+=4
    def parts(at):
        n=struct.unpack_from('<I',d,at)[0]; at+=4; vs=0
        for _ in range(n):
            l=struct.unpack_from('<H',d,at)[0]; at+=2+l
            v=struct.unpack_from('<I',d,at)[0]; at+=4+v*28; vs+=v
        return at,n,vs
    at,n,vs=parts(at); out=[(0,n,vs)]
    if ver==2:
        c=struct.unpack_from('<I',d,at)[0]; at+=4
        for _ in range(c):
            cell=struct.unpack_from('<f',d,at)[0]; at+=4
            at,n2,v2=parts(at); out.append((round(cell,4),n2,v2))
    return ver,out
tot=0
for p in sorted(glob.glob('assets/**/*.mesh',recursive=True)):
    ver,o=rd(p); sz=os.path.getsize(p)
    print(f"{os.path.basename(p):28s} {sz/1e6:7.1f}MB v{ver} parts={o[0][1]} full_tris={o[0][2]//3} levels=", [(c,v//3) for c,_,v in o[1:]])
