exec(open('/workspace/death-work/v2/compose_v2.py').read().split('# ============== SHEET A')[0])

SW,SH=2300,2050
C=Image.new('RGB',(SW,SH),BG); d=ImageDraw.Draw(C)
text(d,(70,40),'GRIM vs DEATH v2  -  same scale',fT(72),PAPER)
text(d,(72,130),"Front ortho, 700 px/m, one ground line, same renderer. Arms lowered 68 deg on both (as on sheet 1).",fR(32),MUTED)
GROUND=1880
def put(tag,name,cx,res):
    im=glowify(name,tag); c=res//2
    C.paste(im,(cx-c,GROUND-(c+int(1.05*700))),im)
xs=[int(SW*0.27),int(SW*0.73)]
for (t,l),x in zip([('gA', 'GRIM (Grim_Reaper.blend)'), ('d', 'DEATH v2 blockout')],xs): put(t,'front',x,1610); text(d,(x,GROUND+30),l,fX(48),PAPER,'ma')
d.line((50,GROUND,SW-50,GROUND),fill=INK,width=6)
for z,lab in ((0.85,'hips 0.85 m'),(1.64,'head pivot 1.64 m')):
    y=GROUND-int(z*700)
    for x in range(50,SW-50,30): d.line((x,y,x+14,y),fill=CALL,width=2)
    text(d,(SW//2,y-8),lab,fB(28),CALL,'md')
C.save(OUT+'death-vs-grim-v2.png'); print('death-vs-grim-v2.png')

SW,SH=3900,2050
C=Image.new('RGB',(SW,SH),BG); d=ImageDraw.Draw(C)
text(d,(70,40),'GRIM vs DEATH v2  -  same scale',fT(72),PAPER)
text(d,(72,130),"Same as death-vs-grim-v2.png, in the .blend rest T-pose. Death v2 is built from Grim_Reaper.blend's own rig and parts.",fR(32),MUTED)
GROUND=1880
def put(tag,name,cx,res):
    im=glowify(name,tag); c=res//2
    C.paste(im,(cx-c,GROUND-(c+int(1.05*700))),im)
xs=[int(SW*0.27),int(SW*0.73)]
for (t,l),x in zip([('gT', 'GRIM (rest T-pose)'), ('dT', 'DEATH v2 (rest T-pose)')],xs): put(t,'front',x,2030); text(d,(x,GROUND+30),l,fX(48),PAPER,'ma')
d.line((50,GROUND,SW-50,GROUND),fill=INK,width=6)
for z,lab in ((0.85,'hips 0.85 m'),(1.64,'head pivot 1.64 m')):
    y=GROUND-int(z*700)
    for x in range(50,SW-50,30): d.line((x,y,x+14,y),fill=CALL,width=2)
    text(d,(SW//2,y-8),lab,fB(28),CALL,'md')
C.save(OUT+'death-vs-grim-v2-tpose.png'); print('death-vs-grim-v2-tpose.png')
