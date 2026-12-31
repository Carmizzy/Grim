from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import json
W='/workspace/death-work/'; OUT='/workspace/grim-concepts/death/'
G='/usr/share/fonts/truetype/sand-box/google/'
def F(n,s): return ImageFont.truetype(n,s)
TITLE=G+'Luckiest Guy/LuckiestGuy-Regular.ttf'
import glob
BC=G+'Barlow Condensed/BarlowCondensed-'
fT=lambda s:F(TITLE,s); fB=lambda s:F(BC+'Bold.ttf',s); fR=lambda s:F(BC+'Medium.ttf',s); fX=lambda s:F(BC+'ExtraBold.ttf',s)
BG=(98,92,107); INK=(14,11,20); PAPER=(240,236,228); MUTED=(205,198,212)
ORANGE=(255,170,40); BLUE=(70,160,255); CALL=(255,214,90)

def glowify(name, tag='d'):
    c=Image.open(W+f'v2/{tag}_{name}_color.png').convert('RGBA')
    m=Image.open(W+f'v2/{tag}_{name}_mask.png').convert('RGBA')
    a=c.split()[3]
    ml=m.convert('L'); ml=Image.composite(ml, Image.new('L',ml.size,0), a)
    # bold outer outline (chunky cartoon silhouette)
    r=max(3,c.size[0]//300)
    sil=a.point(lambda v:255 if v>40 else 0).filter(ImageFilter.MaxFilter(2*r+1))
    base=Image.new('RGBA',c.size,(0,0,0,0)); base.paste(Image.new('RGBA',c.size,INK+(255,)),(0,0),sil)
    base.alpha_composite(c)
    px=base.load(); mp=ml.load()
    for y in range(c.size[1]):
        for x in range(c.size[0]):
            v=mp[x,y]
            if v>192: px[x,y]=(191,241,255,255)
            elif v>64: px[x,y]=(47,123,255,255)
    glow=ml.point(lambda v:255 if v>64 else 0).filter(ImageFilter.GaussianBlur(c.size[0]/120))
    glow=glow.point(lambda v:min(255,int(v*2.2)))
    tint=Image.new('RGBA',c.size,(90,170,255,0)); tint.putalpha(glow)
    out=Image.new('RGBA',c.size,(0,0,0,0)); out.alpha_composite(base); out.alpha_composite(tint)
    # re-stamp the cores on top so they stay crisp
    core=Image.new('RGBA',c.size,(191,241,255,255)); out.paste(core,(0,0),ml.point(lambda v:255 if v>192 else 0))
    return out

def text(d,xy,s,f,fill=PAPER,anchor='la'):
    d.text(xy,s,font=f,fill=fill,anchor=anchor)

def tag_box(d,x,y,s,f,fill,txt=INK,pad=8):
    b=d.textbbox((x,y),s,font=f); d.rounded_rectangle((b[0]-pad,b[1]-pad//2-2,b[2]+pad,b[3]+pad//2+2),8,fill=fill); d.text((x,y),s,font=f,fill=txt)
    return b[2]+pad

def socket_mark(d,x,y,r=20):
    d.ellipse((x-r,y-r,x+r,y+r),outline=ORANGE,width=5); d.line((x-r-10,y,x+r+10,y),fill=ORANGE,width=3); d.line((x,y-r-10,x,y+r+10),fill=ORANGE,width=3)

# ============== SHEET A: turnaround ==============
SW,SH=3600,2300
A=Image.new('RGB',(SW,SH),BG); d=ImageDraw.Draw(A)
text(d,(90,50),'DEATH  -  ISLAND RETIREMENT LOOK',fT(96),PAPER)
text(d,(92,165),"Concept sheet v2 for Carmine's review (rebuilt on Grim's own model parts + rig)  |  Grim's dad as a skeleton tropical tourist  |  front / side / back, same scale, orthographic, shared ground line  |  Dean (concept) -> Brock (3D)",fR(38),MUTED)
GROUND=2030; PXM=700
def place(name,cx):
    im=glowify(name)
    # render center (805,805) = (X 0, Z 1.05); ground Z=0 at row 1540
    A.paste(im,(cx-805, GROUND-1540),im)
CX={'front':1000,'side':1760,'back':2440}
for k,v in CX.items(): place(k,v)
def P(view,X,Z):
    cx=CX[view]; sx = X if view=='front' else (-X if view=='back' else X)
    return (int(cx+sx*PXM), int(GROUND-Z*PXM))
# ground line + view labels
d.line((620,GROUND,2860,GROUND),fill=INK,width=6)
for k,lab in (('front','FRONT'),('side','SIDE (his left)'),('back','BACK')):
    text(d,(CX[k],GROUND+30),lab,fX(46),PAPER,'ma')
# height ruler
RX=2900
d.line((RX,GROUND,RX,GROUND-int(2.2*PXM)),fill=PAPER,width=4)
for i in range(0,23):
    y=GROUND-int(i*0.1*PXM); w=30 if i%5==0 else 15
    d.line((RX,y,RX+w,y),fill=PAPER,width=3)
    if i%5==0: text(d,(RX+40,y),f'{i/10:.1f} m',fB(32),PAPER,'lm')
def hline(Z,label,col,dash=True):
    y=GROUND-int(Z*PXM)
    for x in range(620,RX,28): d.line((x,y,x+14,y),fill=col,width=3)
    text(d,(RX+130,y),label,fB(28),col,'lm')
hline(1.80,"Grim 1.8 m (DESIGN.md)",MUTED)
hline(2.01,"",MUTED)
text(d,(RX+130,GROUND-int(2.01*PXM)-2),"Grim's hood top 2.01 m (in his .blend)",fB(28),MUTED,'lm')
hline(1.96,'',CALL); hline(2.09,'',CALL)
text(d,(RX+130,GROUND-int(1.96*PXM)+14),'skull top ~1.96 m (blockout)',fB(28),CALL,'lm')
text(d,(RX+130,GROUND-int(2.09*PXM)-4),'hat top ~2.09 m (blockout)',fB(28),CALL,'lm')
# height box
bx,by=3080,810
d.rounded_rectangle((bx,by,3540,by+330),18,fill=(60,55,68),outline=CALL,width=4)
text(d,(bx+25,by+20),'HEIGHT',fT(52),CALL)
text(d,(bx+25,by+90),'______ m',fX(64),PAPER)
text(d,(bx+25,by+170),'Carmine to set. Not canon yet.',fB(32),PAPER)
text(d,(bx+25,by+212),"DEAN'S CALL (scale only): Grim's",fR(30),CALL)
text(d,(bx+25,by+248),"own rig + parts; skull 1.18x since",fR(30),CALL)
text(d,(bx+25,by+284),'he has no hood. Same body as Grim.',fR(30),CALL)

# callouts on FRONT view, left column
calls=[ # (label, bone, X, Z, kind)
 ('HAT  (own piece)','head_float',-0.27,1.925,'piece'),
 ('SUNGLASSES  (own piece)','head_float',-0.148,1.84,'piece'),
 ('EYES: small blue fire balls','head_float  GLOW',-0.076,1.818,'glow'),
 ("SKULL  (Grim's skull mesh)",'head_float + jaw',-0.13,1.72,'piece'),
 ('RIBS in open collar','torso',-0.03,1.40,'piece'),
 ('SHIRT SLEEVE  (own piece)','upper_arm.R',-0.27,1.28,'piece'),
 ('ALOHA SHIRT  (own piece)','torso',-0.15,1.10,'piece'),
 ('FOREARM BONE + elbow/wrist knobs','forearm.R',-0.38,0.95,'piece'),
 ('SHORTS WAIST  (own piece)','hips',-0.15,0.84,'piece'),
 ('SHORTS LEG  (own piece)','thigh.R',-0.20,0.65,'piece'),
 ('BONE HAND','hand.R, finger_1-4.R, thumb.R',-0.57,0.45,'piece'),
 ('SHIN BONE + knee/ankle knobs','shin.R',-0.19,0.40,'piece'),
 ('BONE FOOT','foot.R',-0.14,0.15,'piece'),
 ('FLIP-FLOP SANDAL  (own piece)','foot.R',-0.245,0.03,'piece'),
]
LX=90
items=sorted(calls,key=lambda c:-c[3])
tg=[P('front',c[2],c[3])[1] for c in items]; ys=list(tg); SP=84
for it in range(400):
    for i in range(1,len(ys)):
        if ys[i]-ys[i-1]<SP:
            m=(SP-(ys[i]-ys[i-1]))/2; ys[i]+=m; ys[i-1]-=m
    ys=[y+0.05*(t-y) for y,t in zip(ys,tg)]
for i in range(1,len(ys)): ys[i]=max(ys[i],ys[i-1]+SP)
for (lab,bone,X,Z,kind),ly in zip(items,ys):
    ly=int(ly); px,py=P('front',X,Z)
    col = BLUE if kind=='glow' else PAPER
    text(d,(LX,ly-26),lab,fX(36),col)
    text(d,(LX,ly+14),'bone: '+bone,fR(28),MUTED if kind!='glow' else BLUE)
    d.line((LX+510,ly,px-14,py),fill=col,width=3)
    d.ellipse((px-9,py-9,px+9,py+9),fill=col,outline=INK,width=3)
# glow star on eyes
# sockets
for side,X in (('R',-0.514),('L',0.514)):
    px,py=P('front',X,0.612); socket_mark(d,px,py)
    sx,sy=P('side',0,0.80) if side=='R' else (None,None)
px,py=P('front',0.514,0.612)
tag_box(d,px+40,py-22,'SOCKET  hand.L',fX(34),ORANGE)
px,py=P('front',-0.514,0.612)
tag_box(d,px-60,py+190,'SOCKET  hand.R',fX(34),ORANGE)
spx,spy=P('side',0.0,0.612); socket_mark(d,spx,spy)
tag_box(d,spx+45,spy-22,'hand.L',fX(30),ORANGE)
# back view: socket marks
for X in (-0.514,0.514):
    bpx,bpy=P('back',X,0.612); socket_mark(d,bpx,bpy)
# glow tags
for view in ('front','side'):
    gx,gy=P(view,0.076 if view=='front' else -0.17,1.83)
    if view=='side': gx=CX['side']-int(0.24*PXM)
    tag_box(d,gx+(110 if view=='front' else -150),gy+30,'GLOW',fX(32),BLUE)
# right column legend
bx,by=3080,1170
d.rounded_rectangle((bx,by,3540,by+860),18,fill=(60,55,68))
text(d,(bx+25,by+18),'KEY',fT(48),PAPER)
yy=by+80
socket_mark(d,bx+50,yy+20,16); text(d,(bx+90,yy),'Socket (engine name).',fB(32),ORANGE)
yy+=46; text(d,(bx+90,yy),"Same spot as Grim's",fR(30),PAPER)
yy+=36; text(d,(bx+90,yy),'`scythe` joint in hand.R.',fR(30),PAPER)
yy+=60; d.rounded_rectangle((bx+25,yy,bx+75,yy+40),8,fill=BLUE); text(d,(bx+90,yy),'Glow: drawn unshaded',fB(32),BLUE)
yy+=40; text(d,(bx+90,yy),'(glow alpha 250, like Grim\'s',fR(30),PAPER)
yy+=36; text(d,(bx+90,yy),'flame). Eye balls sit just in',fR(30),PAPER)
yy+=36; text(d,(bx+90,yy),'front of the dark lenses so',fR(30),PAPER)
yy+=36; text(d,(bx+90,yy),'they shine through.',fR(30),PAPER)
yy+=60; text(d,(bx+25,yy),'(own piece) = separate rigid',fB(32),PAPER)
yy+=38; text(d,(bx+25,yy),'part riding that bone, so it',fR(30),PAPER)
yy+=36; text(d,(bx+25,yy),'can be swapped or bounce.',fR(30),PAPER)
yy+=56; text(d,(bx+25,yy),'Built from Grim_Reaper.blend:',fB(32),PAPER)
yy+=38; text(d,(bx+25,yy),'his rig, skull, shirt/sleeve, pants,',fR(30),PAPER)
yy+=36; text(d,(bx+25,yy),'arm/hand/shin chunks. .L/.R = his side',fR(30),PAPER)
yy+=56; text(d,(bx+25,yy),'Colors + hex: see sheet 2.',fB(32),CALL)
yy+=38; text(d,(bx+25,yy),'Outfit pieces: DEAN\'S CALL.',fB(32),CALL)
text(d,(90,SH-60),'Blockout v2 = Grim_Reaper.blend re-dressed (death_blockout_v2.blend): same rig, same floating parts, arms lowered 68 deg for the sheet. Concept only. Owner spec: skeleton, typical tropical tourist, sunglasses, small blue fire eyes shining through them.',fR(30),MUTED)
A.save(OUT+'death-sheet-1-turnaround-v2.png')
print('A ok')
