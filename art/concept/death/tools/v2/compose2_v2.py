exec(open('/workspace/death-work/v2/compose_v2.py').read().split('# ============== SHEET A')[0])
SW,SH=3600,2300
B=Image.new('RGB',(SW,SH),BG); d=ImageDraw.Draw(B)
text(d,(90,50),'DEATH  -  COLOR KEY, PIECES & EYES',fT(96),PAPER)
text(d,(92,165),"Sheet 2 of 2 (v2)  |  flat material colors only (no textures), sRGB hex as the converter writes them  |  = GRIM marks a color taken straight from Grim_Reaper.blend",fR(38),MUTED)
KEY=[ # name, hex, used on, glow, from grim
 ('Bone | warm ivory','#E5DFD8','skull, jaw, ribs, arm/leg/hand/foot bones',0,1),
 ('Bone | highlight','#F6F1EA','buttons, elbow + knee rims',0,1),
 ('Socket | deep shadow','#07050D','eye sockets, nose, collar opening',0,1),
 ('Shades | frame','#141019','sunglasses frame + arms',0,0),
 ('Shades | lens','#1C2436','sunglasses lenses (dark, opaque)',0,0),
 ('Glow | blue fire outer','#2F7BFF','eye fire balls + flame tips',1,0),
 ('Glow | blue fire core','#BFF1FF','hot center of each eye',1,0),
 ('Hat | straw','#DDB86C','bucket hat crown + brim',0,0),
 ('Hat | band','#D31221','hat band (= Grim crimson)',0,1),
 ('Shirt | lagoon teal','#22A3A6','aloha shirt body, collar, sleeves',0,0),
 ('Shirt | teal seam','#1A8285','shirt hem, sleeve hems, placket',0,0),
 ('Print | hibiscus crimson','#D31221','big flat hibiscus (= Grim crimson)',0,1),
 ('Print | hibiscus pollen','#FFC62E','flower centers',0,0),
 ('Print | palm leaf','#1F7A4C','big flat leaves',0,0),
 ('Shorts | khaki','#C4A56B','shorts waist + legs',0,0),
 ('Shorts | seam','#9C8150','shorts cuffs + side pockets',0,0),
 ('Sandal | sole','#5B3A22','flip-flop soles',0,0),
 ('Sandal | strap','#A8682F','flip-flop straps + toe post',0,0),
]
text(d,(90,250),'COLOR KEY',fT(56),PAPER)
x0,y0=90,330; RH=104
for i,(n,h,u,g,gr) in enumerate(KEY):
    col=i//9; row=i%9
    x=x0+col*760; y=y0+row*RH
    rgb=tuple(int(h[j:j+2],16) for j in (1,3,5))
    d.rounded_rectangle((x,y,x+150,y+80),12,fill=rgb,outline=INK,width=4)
    if g: d.rounded_rectangle((x-6,y-6,x+156,y+86),15,outline=BLUE,width=4)
    text(d,(x+170,y-2),h,fX(40),PAPER)
    xx=x+170+d.textlength(h,font=fX(40))+14
    if g: xx=tag_box(d,xx,y+4,'GLOW',fX(28),BLUE)+8
    if gr: tag_box(d,xx,y+4,'= GRIM',fX(28),MUTED)
    text(d,(x+170,y+44),n+'  -  '+u,fR(27),MUTED)
# head details
hx0=1660
text(d,(hx0,250),'EYES + SUNGLASSES  (owner spec)',fT(56),PAPER)
for k,(nm,lab) in enumerate((('headfront','FRONT'),('headside','SIDE'),('head34','3/4'))):
    im=glowify(nm).resize((600,600)); X=hx0+k*640; Y=330
    d.rounded_rectangle((X,Y,X+600,Y+600),18,fill=(84,78,93))
    B.paste(im,(X,Y),im); text(d,(X+300,Y+610),lab,fX(38),PAPER,'ma')
# glow notes
ny=1000
for line,c,f in (("Small balls of BLUE FIRE for eyes, shining through the sunglasses.",BLUE,fX(38)),
               ("Owner's words, kept exactly: small, blue, fire, shining through dark lenses.",PAPER,fR(32)),
               ("For Brock: the engine has no see-through glass, so each fire ball (glow) sits just in front of its",PAPER,fR(32)),
               ("lens, with a little flame tip on top. Glow = unshaded, like Grim's eye flame (alpha 250).",PAPER,fR(32)),
               ("Sunglasses are one rigid piece riding head_float; the eye fire rides head_float too (DEAN'S CALL).",CALL,fR(32))):
    text(d,(hx0,ny),line,f,c); ny+=46
# 3/4 blockout + portrait
im=glowify('threequarter'); im=im.crop((250,40,1360,1600)).resize((633,888))
B.paste(im,(hx0-60,1290),im); text(d,(hx0+255,2190),'3/4 blockout v2 (Grim parts)',fX(32),PAPER,'ma')
p=Image.open(OUT+'death-portrait-v1.png').convert('RGB'); p=p.resize((666,888))
B.paste(p,(hx0+560,1290)); d.rectangle((hx0+560,1290,hx0+560+666,1290+888),outline=INK,width=5)
text(d,(hx0+560+333,2190),'mood portrait (not to scale)',fX(32),PAPER,'ma')
# calls + questions
qx=hx0+1290; qy=1290
d.rounded_rectangle((qx,qy,3550,2210),18,fill=(60,55,68))
text(d,(qx+22,qy+16),'OPEN QUESTIONS',fT(44),CALL)
qs=['1. His height in metres?','2. Keep this outfit, or other','   tourist pieces (camera, lei,','   socks + sandals, fanny pack)?',
    '3. Does he still carry a scythe','   (Death\'s Scythe exists in the','   repo) or is it retired too?','4. Shirt color: teal OK, or tie','   it more to Grim\'s black/red?',
    '5. Hat: straw bucket hat OK?','6. Skull 1.18x bigger than','   Grim\'s OK, or same size?']
yy=qy+80
for q in qs: text(d,(qx+22,yy),q,fR(31),PAPER); yy+=52
# spec vs calls box (left bottom)
cy=1300
d.rounded_rectangle((90,cy,1560,2210),18,fill=(60,55,68))
text(d,(115,cy+16),"OWNER SPEC (Carmine)",fT(44),PAPER)
spec=['Death, Grim\'s dad, retiring to an island paradise','Typical tropical tourist','A skeleton',
      'Sunglasses','Small balls of blue fire for eyes, shining through the sunglasses']
yy=cy+76
for s_ in spec: text(d,(130,yy),'+ '+s_,fB(32),PAPER); yy+=44
yy+=18
text(d,(115,yy),"DEAN'S CALLS (overrule any of these)",fT(44),CALL); yy+=62
calls_=['Outfit: teal aloha shirt worn open at the collar (ribs show), khaki shorts,',
        '   brown flip-flops, straw bucket hat with a crimson band',
        'Big flat hibiscus + leaf print in Grim\'s crimson; bone buttons',
        'Body = Grim_Reaper.blend itself: his rig, skull, shirt/sleeve/pants',
        '   volumes; bare bone = his forearm/hand/shin chunks in ivory + knob ends',
        'Grim\'s skull scaled 1.18x (no hood to bulk the head)',
        'Baggy shorts: Grim\'s thigh pieces widened; new chunky waist + bone feet',
        'Arms lowered 68 deg for the sheet; no scythe, robe or props',
        'Sockets: only hand.R / hand.L (where Grim holds his scythe)']
for c_ in calls_: text(d,(130,yy),c_,fR(30),CALL if not c_.startswith('   ') else CALL); yy+=42
B.save(OUT+'death-sheet-2-colors-and-details-v2.png'); print('B ok')
