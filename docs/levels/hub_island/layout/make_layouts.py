# Top-down layout sketches for a larger Death's Bungalow island (design only, nothing in the repo changes).
# Modules (bungalow+plaza, vendor, soul restoration, memory wall, dock+portal) keep their size and are only
# moved (no rotation, no scale). Their floor/blocked cells come from the real ground.hf.
import numpy as np, math, heapq, json, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont
H=np.load('/workspace/rusty/island/h.npy'); BL=np.load('/workspace/rusty/island/b.npy')
hx0,hz0,hc=-28.204591751098633,-22.652984619140625,0.25
hnz,hnx=H.shape
HF=~np.isnan(H)
C=0.25
GX0,GX1,GZ0,GZ1=-75.0,45.0,-60.0,40.0
NX=int((GX1-GX0)/C); NZ=int((GZ1-GZ0)/C)
XS=GX0+(np.arange(NX)+.5)*C; ZS=GZ0+(np.arange(NZ)+.5)*C
XX,ZZ=np.meshgrid(XS,ZS)
WIN={'bungalow':(-11,9.9,-15,11),'vendor':(10,20,-12,-3.5),'soul':(-22,-12,-11,-1),'memory':(-20,-12,5,9.5)}
PLAT=(18.5,28,18.5,26)
SPAWN=(21.5,19.3); PORTAL=(23,22.1); P0=(20.2,18.8)
DECK=(-2,-5); VENDOR_M=(15,-6); SOUL_M=(-17,-6); MEM_M=(-16,8); FIRE=(0,3)
FILLER_BLOCK=0.239
def hfsample(x,z):
    i=((x-hx0)//hc).astype(int); j=((z-hz0)//hc).astype(int)
    ok=(i>=0)&(i<hnx)&(j>=0)&(j<hnz)
    i=np.clip(i,0,hnx-1); j=np.clip(j,0,hnz-1)
    fl=HF[j,i]&ok; bl=(BL[j,i]==1)&fl
    return fl,bl
def ellipse(cx,cz,rx,rz,rot=0):
    c,s=math.cos(rot),math.sin(rot)
    u=(XX-cx)*c+(ZZ-cz)*s; v=-(XX-cx)*s+(ZZ-cz)*c
    return (u/rx)**2+(v/rz)**2<=1
def rect(x0,x1,z0,z1): return (XX>=x0)&(XX<=x1)&(ZZ>=z0)&(ZZ<=z1)
def thick(poly,w):
    m=np.zeros(XX.shape,bool)
    for (ax,az),(bx,bz) in zip(poly[:-1],poly[1:]):
        dx,dz=bx-ax,bz-az; L2=dx*dx+dz*dz
        t=np.clip(((XX-ax)*dx+(ZZ-az)*dz)/L2,0,1)
        m|=np.hypot(XX-(ax+t*dx),ZZ-(az+t*dz))<=w/2
    return m
def smooth(m,sig):
    im=Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(sig/C))
    return np.array(im)>127
def build(opt):
    land=np.zeros(XX.shape,bool)
    for sh in opt['shapes']:
        if sh[0]=='e': land|=ellipse(*sh[1:])
        elif sh[0]=='t': land|=thick(sh[1],sh[2])
        elif sh[0]=='cur':
            fl,_=hfsample(XX,ZZ)
            fl&=~thick([(10.6,8.7),(20.2,18.8)],6.6)&~rect(*PLAT)
            im=Image.fromarray((fl*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(sh[1]/C*0.9))
            land|=np.array(im)>int(255*sh[2])
    for sh in opt['shapes']:
        if sh[0]=='s': land&=~ellipse(*sh[1:])
    mods={}
    walk=np.zeros(XX.shape,bool); blocked=np.zeros(XX.shape,bool); forced=np.zeros(XX.shape,bool); forced_in=np.zeros(XX.shape,bool)
    for name,(a,b,c_,d) in WIN.items():
        dx,dz=opt['shift'][name]
        m=rect(a+dx,b+dx,c_+dz,d+dz)
        forced|=rect(a+dx-3,b+dx+3,c_+dz-3,d+dz+3); forced_in|=m
        srcx=XX-dx; srcz=ZZ-dz
        fl,bl=hfsample(srcx,srcz)
        inside=m
        blocked[inside]=bl[inside]
        mods[name]=m
    land|=forced
    land=smooth(land,2.0)
    land&=~ellipse(*opt['keepout'])
    land|=forced_in
    # pier: march from P0 along heading until land
    hd=math.radians(opt['pier_heading']); dirx,dirz=math.sin(hd),math.cos(hd)
    # heading given as math bearing 0=+z, so 225 -> (-.707,-.707)
    pts=[P0]; t=0.0
    while t<80:
        px,pz=P0[0]+dirx*t,P0[1]+dirz*t
        i=int((px-GX0)//C); j=int((pz-GZ0)//C)
        if 0<=i<NX and 0<=j<NZ and land[j,i] and not blocked[j,i]:
            t+=1.5; break
        t+=0.5
    pend=(P0[0]+dirx*t,P0[1]+dirz*t)
    pier=thick([P0,pend],2.4)
    plat=rect(*PLAT)
    fp,bp=hfsample(XX,ZZ)
    # platform: real cells of the current map (platform not moved)
    pw=plat&fp&~bp
    filler=land&~forced_in&~plat
    # filler is open sand with the same scenery density as today (24% blocked)
    walk_area=(filler.sum()*(1-FILLER_BLOCK))*C*C
    wm=forced_in&~blocked
    walk_area+=wm.sum()*C*C
    pier_only=pier&~land&~plat
    walk_area+=pier_only.sum()*C*C+pw.sum()*C*C
    # path grid (filler fully walkable; windows use real blocked)
    wk=(land&~blocked)|pier|pw
    wk&=~(plat&~pw)
    return dict(land=land,wk=wk,pier=pier,plat=plat,pend=pend,pier_len=t,walk_area=walk_area,blocked=blocked,mods=mods,forced=forced,land_area=(land.sum())*C*C)
def dijkstra(wk,src,step=2):
    # coarse grid (every 2nd cell = 0.5 m)
    W=wk[::step,::step].copy()
    # a cell is walkable at coarse if >= 3 of 4 fine cells walkable (keeps thin gaps shut)
    nz,nx=W.shape; cs=C*step
    si=int((src[0]-GX0)//cs); sj=int((src[1]-GZ0)//cs)
    D=np.full(W.shape,np.inf); D[sj,si]=0; pq=[(0,sj,si)]; P={}
    nb=[(dr,dc,math.hypot(dr,dc)) for dr in(-2,-1,0,1,2) for dc in(-2,-1,0,1,2) if (dr or dc) and (abs(dr)<2 or abs(dc)<2 or False) and not (abs(dr)==2 and abs(dc)==2) and math.gcd(abs(dr),abs(dc))==1]
    while pq:
        d,r,c=heapq.heappop(pq)
        if d>D[r,c]: continue
        for dr,dc,l in nb:
            R,Cc=r+dr,c+dc
            if 0<=R<nz and 0<=Cc<nx and W[R,Cc]:
                nd=d+l*cs
                if nd<D[R,Cc]: D[R,Cc]=nd; P[(R,Cc)]=(r,c); heapq.heappush(pq,(nd,R,Cc))
    return D,P,cs
def snap(D,x,z,cs):
    i=int((x-GX0)//cs); j=int((z-GZ0)//cs)
    best=None
    for r in range(-6,7):
        for c in range(-6,7):
            jj,ii=j+r,i+c
            if 0<=jj<D.shape[0] and 0<=ii<D.shape[1] and np.isfinite(D[jj,ii]):
                dd=r*r+c*c
                if best is None or dd<best[0]: best=(dd,jj,ii)
    return best[1],best[2]
def route(P,j,i,cs):
    pts=[(j,i)]
    while pts[-1] in P: pts.append(P[pts[-1]])
    return [(GX0+(c+.5)*cs,GZ0+(r+.5)*cs) for r,c in pts[::-1]]

# ---------------------------------------------------------------- the options
# shifts: (dx,dz) in metres applied to each module (multiples of 0.25). Dock, portal and spawn never move.
OPTIONS={}
OPTIONS['A']=dict(
    title='Option A: Wider yard',
    shift={'bungalow':(0,0),'vendor':(10,-8),'soul':(-12,-6),'memory':(-11,11)},
    shapes=[('e',-2,-3,35,28,0),('e',22,-12,12,12,0),('e',-27,3,11,18,0)],
    keepout=(22,21,14,14,0), pier_heading=225,
    open_spaces=[(-4,-26,'room for a future spot\n(Carmine decides)')],
    paths=[],
    spawn_note='')
OPTIONS['B']=dict(
    title='Option B: Long pier, grand axis',
    shift={'bungalow':(-10,-14.5),'vendor':(2,-12),'soul':(-22,-8),'memory':(-20,6)},
    shapes=[('e',-14,-12,36,27,0),('e',12,-14,14,12,0),('e',-30,0,16,16,0)],
    keepout=(22,21,25,25,0), pier_heading=225,
    open_spaces=[(-4,-33,'room for a future spot\n(Carmine decides)'),(-34,-34,'room for a future spot\n(Carmine decides)')],
    paths=[],spawn_note='')
OPTIONS['C']=dict(
    title='Option C: Bay',
    shift={'bungalow':(-14,-26),'vendor':(2,-14),'soul':(-28,-10),'memory':(-26,2)},
    shapes=[('e',-18,-31,34,13,0),('e',-42,-12,13,30,0),('e',12,-14,15,28,0)],
    keepout=(22,21,10,10,0), pier_heading=225,
    open_spaces=[(16,-35,'room for a future spot\n(Carmine decides)')],
    paths=[],
    spawn_note='')

# ---------------------------------------------------------------- stats
def current_grid():
    fl,bl=hfsample(XX,ZZ)
    return fl,bl
def marker_pos(opt,name):
    m={'deck':('bungalow',DECK),'fire':('bungalow',FIRE),'vendor':('vendor',VENDOR_M),'soul':('soul',SOUL_M),'memory':('memory',MEM_M)}[name]
    dx,dz=opt['shift'][m[0]]; return (m[1][0]+dx,m[1][1]+dz)
def stats(wk,targets):
    D,P,cs=dijkstra(wk,SPAWN)
    out={}; routes={}
    for k,(x,z) in targets.items():
        j,i=snap(D,x,z,cs); out[k]=D[j,i]; routes[k]=route(P,j,i,cs)
    fin=np.isfinite(D); jj,ii=np.where(fin); k=np.argmax(D[jj,ii]); far=(GX0+(ii[k]+.5)*cs,GZ0+(jj[k]+.5)*cs)
    D2,P2,_=dijkstra(wk,far); fin2=np.isfinite(D2); out['end_to_end']=float(D2[fin2].max())
    out['reach_area']=int(fin.sum())*cs*cs
    return out,routes
def current_stats():
    fl,bl=current_grid()
    wk=fl&~bl
    t={'deck':DECK,'fire':FIRE,'vendor':VENDOR_M,'soul':SOUL_M,'memory':MEM_M}
    o,_=stats(wk,t); o['walk_area']=wk.sum()*C*C; o['land_area']=None
    return o

# ---------------------------------------------------------------- drawing
PX=8
FONT=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',13)
FONTB=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',15)
FONTS=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',11)
def W2P(x,z): return ((x-GX0)*PX,(z-GZ0)*PX)
def render(name,opt,res,cur,routes,fname):
    nzp,nxp=NZ,NX
    img=np.zeros((NZ,NX,3),np.uint8); img[:]=(16,34,58)
    curfl,curbl=current_grid()
    new=res['land']|res['pier']|res['plat']
    img[new]=(222,192,132)
    img[res['blocked']&res['land']]=(150,72,62)
    img[res['pier']&~res['land']]=(160,112,64)
    pl=res['plat']; fp,bp=hfsample(XX,ZZ)
    img[pl&fp&~bp]=(160,112,64); img[pl&bp]=(110,70,50)
    # current outline: faint white fill + thin edge
    cm=curfl
    edge=cm&~(np.roll(cm,1,0)&np.roll(cm,-1,0)&np.roll(cm,1,1)&np.roll(cm,-1,1))
    # faint tint of the current land
    tint=cm&~new
    img[tint]=(0.7*img[tint]+0.3*np.array([255,255,255])).astype(np.uint8)
    both=cm&new
    img[both]=(0.82*img[both]+0.18*np.array([255,255,255])).astype(np.uint8)
    # thin edge dilated a bit
    e2=edge
    img[e2]=(255,255,255)
    big=Image.fromarray(img).resize((NX*PX//4*1,NZ*PX//4*1),Image.NEAREST) if False else Image.fromarray(img).resize((int((GX1-GX0)*PX),int((GZ1-GZ0)*PX)),Image.NEAREST)
    base=big.convert('RGBA'); ov=Image.new('RGBA',base.size,(0,0,0,0)); d=ImageDraw.Draw(ov)
    # grid
    for gx in range(int(GX0),int(GX1)+1,10):
        X,_=W2P(gx,0); d.line((X,0,X,base.size[1]),fill=(255,255,255,45),width=1)
        if gx%20==0: d.text((X+2,2),str(gx),fill=(255,255,255,200),font=FONTS)
    for gz in range(int(GZ0),int(GZ1)+1,10):
        _,Y=W2P(0,gz); d.line((0,Y,base.size[0],Y),fill=(255,255,255,45),width=1)
        if gz%20==0: d.text((2,Y+2),'z%d'%gz,fill=(255,255,255,200),font=FONTS)
    # sightline wedge from spawn (facing 229 deg, +-38 deg)
    a0=math.radians(229)
    poly=[W2P(*SPAWN)]
    for k in range(-38,39,4):
        a=a0+math.radians(k); poly.append(W2P(SPAWN[0]+math.sin(a)*70,SPAWN[1]+math.cos(a)*70))
    d.polygon(poly,fill=(255,240,120,28))
    # paths (stone)
    sh=opt['shift']
    Fp=(FIRE[0]+sh['bungalow'][0],FIRE[1]+sh['bungalow'][1])
    anchors=[res['pend'],(DECK[0]+sh['bungalow'][0],DECK[1]+sh['bungalow'][1]+4),(VENDOR_M[0]+sh['vendor'][0],-3.0+sh['vendor'][1]),(SOUL_M[0]+sh['soul'][0],0.0+sh['soul'][1]),(MEM_M[0]+sh['memory'][0],10.5+sh['memory'][1])]
    for n,aP in enumerate(anchors):
        mx,mz=(Fp[0]+aP[0])/2,(Fp[1]+aP[1])/2; ddx,ddz=aP[0]-Fp[0],aP[1]-Fp[1]; L=math.hypot(ddx,ddz) or 1
        off=(3.5 if n%2 else -3.5) if n>0 else 0
        pts=[Fp,(mx-ddz/L*off,mz+ddx/L*off),aP]
        d.line([W2P(*p) for p in pts],fill=(176,176,190,200),width=int(2.0*PX),joint='curve')
    for pth in opt['paths']:
        d.line([W2P(*p) for p in pth],fill=(176,176,190,200),width=int(2.0*PX),joint='curve')
    # computed route to the bungalow deck
    rt=routes['deck']; d.line([W2P(*p) for p in rt],fill=(40,230,90,255),width=4,joint='curve')
    # open spaces
    for (x,z,lab) in opt['open_spaces']:
        X,Y=W2P(x,z); r=5*PX
        for k in range(0,360,24):
            a=math.radians(k); b=math.radians(k+12)
            d.line((X+r*math.cos(a),Y+r*math.sin(a),X+r*math.cos(b),Y+r*math.sin(b)),fill=(255,255,255,255),width=2)
        if lab: d.multiline_text((X-r+4,Y-12),lab,fill=(255,255,255,255),font=FONTS,align='center')
    # module outlines + labels
    names={'bungalow':'Bungalow\n(rest deck)','vendor':'Vendor','soul':'Soul\nrestoration','memory':'Memory\nwall'}
    for k,(a,b,c_,dd) in WIN.items():
        dx,dz=opt['shift'][k]
        x0p,y0p=W2P(a+dx,c_+dz); x1p,y1p=W2P(b+dx,dd+dz)
        d.rectangle((x0p,y0p,x1p,y1p),outline=(255,255,255,170),width=1)
        if k=='bungalow': d.multiline_text((x0p+6,y0p+4),names[k],fill=(255,255,255,255),font=FONTB)
        else: d.multiline_text((x0p+4,y0p-30 if k!='memory' else y1p+3),names[k].replace('\n',' '),fill=(255,255,255,255),font=FONTB)
    fx,fy=W2P(FIRE[0]+opt['shift']['bungalow'][0],FIRE[1]+opt['shift']['bungalow'][1])
    d.ellipse((fx-6,fy-6,fx+6,fy+6),fill=(190,90,255,255)); d.text((fx+9,fy-6),'plaza + soul fire (hub arrival)',fill=(255,255,255,255),font=FONT)
    # dock/portal/spawn
    px_,py_=W2P(*PORTAL); r=1.7*PX
    d.ellipse((px_-r,py_-r,px_+r,py_+r),outline=(190,90,255,255),width=2); d.ellipse((px_-5,py_-5,px_+5,py_+5),fill=(190,90,255,255))
    d.text((px_-20,py_+r+3),'portal',fill=(255,255,255,255),font=FONT)
    d.text((px_-52,py_+r+17),'dock + portal',fill=(255,255,255,255),font=FONTB)
    sx,sy=W2P(*SPAWN); d.ellipse((sx-7,sy-7,sx+7,sy+7),fill=(255,50,50,255),outline=(255,255,255,255))
    ex,ey=sx+math.sin(a0)*34,sy+math.cos(a0)*34; d.line((sx,sy,ex,ey),fill=(255,50,50,255),width=3)
    d.text((sx+10,sy-22),'PLANNED SPAWN 21.5 1.9 19.3 facing 229',fill=(255,150,150,255),font=FONT)
    # backdrop note
    d.text((W2P(-72,-59)[0],W2P(-72,-59)[1]),'^ skull-volcano backdrop (scenery) lies north-west beyond this edge',fill=(255,255,255,230),font=FONTS)
    out=Image.alpha_composite(base,ov).convert('RGB')
    # text panel
    PH=170; panel=Image.new('RGB',(out.size[0],PH),(24,24,30)); pd=ImageDraw.Draw(panel)
    pd.text((10,6),opt['title'],fill=(255,255,255),font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',20))
    for n,line in enumerate(res['lines']): pd.text((10,34+n*18),line,fill=(235,235,235),font=FONT)
    leg0='Legend: sand = land, red-brown = blocked (buildings/props from today\'s ground.hf), wood = dock, grey band = new stone path (Blender), green = walk spawn -> bungalow deck, yellow wedge = view from spawn, faint white = TODAY\'S island, dashed ring = open space, grid 10 m'
    pd.text((10,PH-34),leg0[:140],fill=(190,190,200),font=FONTS); pd.text((10,PH-20),leg0[140:],fill=(190,190,200),font=FONTS)
    full=Image.new('RGB',(out.size[0],out.size[1]+PH)); full.paste(out,(0,0)); full.paste(panel,(0,out.size[1]))
    full.save(fname)
    return full

if __name__=='__main__':
    cur=current_stats()
    print('CURRENT',{k:(round(v,1) if v else v) for k,v in cur.items()})
    which=sys.argv[1:] or ['A','B','C']
    summary={'current':{k:(float(v) if v is not None else None) for k,v in cur.items()}}
    for key in which:
        opt=OPTIONS[key]; res=build(opt)
        t={'deck':marker_pos(opt,'deck'),'fire':marker_pos(opt,'fire'),'vendor':marker_pos(opt,'vendor'),'soul':marker_pos(opt,'soul'),'memory':marker_pos(opt,'memory')}
        st,routes=stats(res['wk'],t)
        lj,li=np.where(res['land']); 
        bx=(XS[li].min(),XS[li].max()); bz=(ZS[lj].min(),ZS[lj].max())
        # backdrop gap
        bd=(-58.3,-24.0,-88.0,-59.7)
        dxm=np.maximum(np.maximum(bd[0]-XS[li],XS[li]-bd[1]),0); dzm=np.maximum(np.maximum(bd[2]-ZS[lj],ZS[lj]-bd[3]),0)
        gap=float(np.hypot(dxm,dzm).min())
        res['lines']=[
            'Land footprint %.0f x %.0f m (today 53 x 46), land %.0f m2 (today ~1,700). Walkable ~%.0f m2 (today 1,457, +%.0f%%); The Cell ~4,200 m2.'%(bx[1]-bx[0],bz[1]-bz[0],res['land_area'],res['walk_area'],100*(res['walk_area']/1457-1)),
            'Pier %.0f m long (today ~14). Spawn -> bungalow deck %.0f m = %.1f s at run_speed 9 (today %.0f m = %.1f s).'%(res['pier_len'],st['deck'],st['deck']/9,cur['deck'],cur['deck']/9),
            'Spawn -> vendor %.0f m (%.1f s), soul restoration %.0f m (%.1f s), memory wall %.0f m (%.1f s), plaza fire %.0f m (%.1f s).'%(st['vendor'],st['vendor']/9,st['soul'],st['soul']/9,st['memory'],st['memory']/9,st['fire'],st['fire']/9),
            'Longest walk end to end %.0f m = %.1f s (today %.0f m = %.1f s). Skull-volcano backdrop gap to shore %.0f m (today ~39 m).'%(st['end_to_end'],st['end_to_end']/9,cur['end_to_end'],cur['end_to_end']/9,gap),
        ]
        for l in res['lines']: print(key,l)
        render(key,opt,res,cur,routes,'/workspace/rusty/island/layout/layout_%s.png'%key)
        summary[key]=dict(footprint=[float(bx[1]-bx[0]),float(bz[1]-bz[0])],bbox_x=[float(v) for v in bx],bbox_z=[float(v) for v in bz],land=float(res['land_area']),walk=float(res['walk_area']),pier=float(res['pier_len']),**{k:float(v) for k,v in st.items()},gap=gap)
    json.dump(summary,open('/workspace/rusty/island/layout/summary_%s.json'%''.join(which),'w'),indent=1)
