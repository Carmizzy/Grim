# Death (tourist) blockout for the concept sheet. Concept only, not a game asset.
import bpy, bmesh, math, json, sys
from mathutils import Vector

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

def srgb_to_lin(c):
    return c/12.92 if c <= 0.04045 else ((c+0.055)/1.055)**2.4
PAL = {
 'Bone | warm ivory':'#E5DFD8', 'Bone | highlight':'#F6F1EA', 'Socket | deep shadow':'#07050D',
 'Shirt | lagoon teal':'#22A3A6', 'Print | hibiscus crimson':'#D31221', 'Print | hibiscus pollen':'#FFC62E',
 'Print | palm leaf':'#1F7A4C', 'Shirt | buttons':'#F6F1EA',
 'Shorts | khaki':'#C4A56B', 'Shorts | seam':'#9C8150',
 'Sandal | sole':'#5B3A22', 'Sandal | strap':'#A8682F',
 'Hat | straw':'#DDB86C', 'Hat | band':'#D31221',
 'Shades | frame':'#141019', 'Shades | lens':'#1C2436',
 'Glow | blue fire outer':'#2F7BFF', 'Glow | blue fire core':'#BFF1FF',
}
MATS = {}
for n,h in PAL.items():
    m = bpy.data.materials.new(n)
    rgb = [srgb_to_lin(int(h[i:i+2],16)/255) for i in (1,3,5)]
    m.diffuse_color = (*rgb, 1)
    MATS[n] = m

PARTS = []
def tag(o, mat, bone, piece):
    o.data.materials.append(MATS[mat])
    o['bone'] = bone; o['piece'] = piece
    PARTS.append(o)
    return o

def bevel(o, w=0.02, seg=3):
    md = o.modifiers.new('bev','BEVEL'); md.width = w; md.segments = seg; md.limit_method='ANGLE'
    o.modifiers.new('ws','WEIGHTED_NORMAL')
def smooth(o):
    for p in o.data.polygons: p.use_smooth = True

def box(name, size, loc, mat, bone, piece, bev=0.02, rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=[math.radians(a) for a in rot])
    o = bpy.context.object; o.name = name; o.scale = size
    bpy.ops.object.transform_apply(scale=True)
    if bev: bevel(o, bev)
    return tag(o, mat, bone, piece)

def sph(name, size, loc, mat, bone, piece, rot=(0,0,0)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1, location=loc, rotation=[math.radians(a) for a in rot])
    o = bpy.context.object; o.name = name; o.scale = size
    bpy.ops.object.transform_apply(scale=True); smooth(o)
    return tag(o, mat, bone, piece)

def cyl(name, r1, r2, p1, p2, mat, bone, piece, sx=1.0, sy=1.0):
    p1, p2 = Vector(p1), Vector(p2); d = p2-p1
    bpy.ops.mesh.primitive_cone_add(vertices=32, radius1=r1, radius2=r2, depth=d.length, location=(p1+p2)/2)
    o = bpy.context.object; o.name = name
    o.scale = (sx, sy, 1); bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    o.location = (p1+p2)/2
    o.rotation_mode='QUATERNION'; o.rotation_quaternion = d.to_track_quat('Z','Y')
    smooth(o); bevel(o, 0.012)
    return tag(o, mat, bone, piece)

def flower(name, r, loc, normal, mat_petal, bone, piece, rot0=0.0):
    bm = bmesh.new(); vs=[]
    N=60
    for i in range(N):
        t = 2*math.pi*i/N
        rr = r*(0.55+0.45*abs(math.cos(2.5*(t+rot0))))
        vs.append(bm.verts.new((rr*math.cos(t), rr*math.sin(t), 0)))
    f = bm.faces.new(vs)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    for v in [e for e in ext['geom'] if isinstance(e,bmesh.types.BMVert)]: v.co.z += 0.008
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o)
    o.location = loc; o.rotation_mode='QUATERNION'; o.rotation_quaternion = Vector(normal).to_track_quat('Z','Y')
    tag(o, mat_petal, bone, piece)
    c = sph(name+'_pollen', (r*0.22, r*0.22, 0.012), (0,0,0), 'Print | hibiscus pollen', bone, piece)
    c.location = Vector(loc) + Vector(normal)*0.01
    c.rotation_mode='QUATERNION'; c.rotation_quaternion = Vector(normal).to_track_quat('Z','Y')
    return o

def leaf(name, size, loc, normal, ang, bone, piece):
    o = sph(name, (size[0], size[1], 0.006), (0,0,0), 'Print | palm leaf', bone, piece)
    o.location = loc; o.rotation_mode='QUATERNION'
    q = Vector(normal).to_track_quat('Z','Y')
    from mathutils import Quaternion
    o.rotation_quaternion = q @ Quaternion((0,0,1), math.radians(ang))
    return o

# ---------------- proportions (taken from Grim's bones.txt) -------------
HIPS = 0.85; TORSO = 1.00; HEAD = 1.64   # Grim: hips 0.85, torso +0.15, head_float +0.64
FRONT = -1  # front is -Y

# ---- head_float: skull, jaw
sph('Skull_Cranium', (0.165, 0.15, 0.15), (0, 0, HEAD+0.08), 'Bone | warm ivory', 'head_float', 'Skull')
box('Skull_Cheeks', (0.27, 0.22, 0.10), (0, -0.01, HEAD+0.005), 'Bone | warm ivory', 'head_float', 'Skull', bev=0.045)
sph('Skull_Nasal', (0.022, 0.01, 0.03), (0, -0.122, HEAD+0.005), 'Socket | deep shadow', 'head_float', 'Skull')
box('Jaw', (0.22, 0.18, 0.075), (0, -0.015, HEAD-0.075), 'Bone | warm ivory', 'jaw', 'Jaw', bev=0.03)
for i,x in enumerate((-0.06,-0.02,0.02,0.06)):
    box(f'Jaw_ToothLine{i}', (0.006, 0.01, 0.07), (x, -0.105, HEAD-0.045), 'Socket | deep shadow', 'jaw', 'Jaw', bev=0)
box('Jaw_MouthLine', (0.17, 0.01, 0.007), (0, -0.106, HEAD-0.045), 'Socket | deep shadow', 'jaw', 'Jaw', bev=0)

# ---- sunglasses (own piece, child of head_float)
EYE_Z = HEAD+0.075; LENS_Y = -0.168
for s in (-1,1):
    box(f'Shades_Lens{"LR"[s>0]}', (0.112, 0.016, 0.078), (s*0.068, LENS_Y, EYE_Z), 'Shades | lens', 'head_float', 'Sunglasses', bev=0.02)
    box(f'Shades_Rim{"LR"[s>0]}', (0.128, 0.012, 0.094), (s*0.068, LENS_Y+0.008, EYE_Z), 'Shades | frame', 'head_float', 'Sunglasses', bev=0.024)
    box(f'Shades_Temple{"LR"[s>0]}', (0.014, 0.19, 0.016), (s*0.168, LENS_Y+0.105, EYE_Z+0.02), 'Shades | frame', 'head_float', 'Sunglasses', bev=0.004)
box('Shades_TopBar', (0.29, 0.016, 0.02), (0, LENS_Y+0.004, EYE_Z+0.038), 'Shades | frame', 'head_float', 'Sunglasses', bev=0.006)

# ---- blue fire eyes (glow), shining through the lenses
for s in (-1,1):
    sph(f'Eye_BlueFire{"LR"[s>0]}', (0.03, 0.012, 0.03), (s*0.068, LENS_Y-0.012, EYE_Z-0.004), 'Glow | blue fire outer', 'head_float', 'Eye flames (glow)')
    bpy.ops.mesh.primitive_cone_add(vertices=24, radius1=0.022, radius2=0.0, depth=0.05, location=(s*0.068, LENS_Y-0.013, EYE_Z+0.03))
    o=bpy.context.object; o.name=f'Eye_BlueFireTip{"LR"[s>0]}'; o.scale=(1,0.45,1); bpy.ops.object.transform_apply(scale=True); smooth(o)
    tag(o, 'Glow | blue fire outer', 'head_float', 'Eye flames (glow)')
    sph(f'Eye_BlueFireCore{"LR"[s>0]}', (0.014, 0.008, 0.014), (s*0.068, LENS_Y-0.022, EYE_Z-0.006), 'Glow | blue fire core', 'head_float', 'Eye flames (glow)')

# ---- hat (own piece, child of head_float)
HAT_Z = HEAD+0.205
cyl('Hat_Crown', 0.165, 0.145, (0,0.005,HAT_Z), (0,0.005,HAT_Z+0.13), 'Hat | straw', 'head_float', 'Hat')
cyl('Hat_Band', 0.168, 0.162, (0,0.005,HAT_Z+0.005), (0,0.005,HAT_Z+0.04), 'Hat | band', 'head_float', 'Hat')
cyl('Hat_Brim', 0.30, 0.17, (0,0.005,HAT_Z-0.045), (0,0.005,HAT_Z+0.005), 'Hat | straw', 'head_float', 'Hat')

# ---- torso: aloha shirt + visible ribs/spine at the open collar
ST, SB = TORSO+0.52, TORSO-0.06     # shirt top / bottom (hangs untucked over shorts)
box('Shirt_Body', (0.50, 0.29, ST-SB), (0, 0, (ST+SB)/2), 'Shirt | lagoon teal', 'torso', 'Aloha shirt', bev=0.05)
# open collar: dark V with sternum + ribs
bm = bmesh.new()
pts = [(-0.11, ST-0.01), (0.11, ST-0.01), (0, ST-0.21)]
vs = [bm.verts.new((x, 0, z)) for x,z in pts]; f=bm.faces.new(vs)
ext = bmesh.ops.extrude_face_region(bm, geom=[f])
for v in [e for e in ext['geom'] if isinstance(e,bmesh.types.BMVert)]: v.co.y -= 0.01
me = bpy.data.meshes.new('Collar_V'); bm.to_mesh(me); bm.free()
o = bpy.data.objects.new('Shirt_CollarOpening', me); sc.collection.objects.link(o); o.location=(0,-0.149,0)
tag(o, 'Socket | deep shadow', 'torso', 'Ribcage (in collar)')
box('Rib_Sternum', (0.03, 0.012, 0.15), (0, -0.162, ST-0.09), 'Bone | warm ivory', 'torso', 'Ribcage (in collar)', bev=0.01)
for i,(w,z) in enumerate(((0.17,ST-0.04),(0.12,ST-0.085),(0.08,ST-0.13))):
    box(f'Rib_{i}', (w, 0.012, 0.022), (0, -0.16, z), 'Bone | warm ivory', 'torso', 'Ribcage (in collar)', bev=0.008)
for s in (-1,1):  # collar flaps
    box(f'Shirt_Collar{"LR"[s>0]}', (0.12, 0.03, 0.07), (s*0.115, -0.13, ST-0.005), 'Shirt | lagoon teal', 'torso', 'Aloha shirt', bev=0.015, rot=(0,s*-35,0))
for i,z in enumerate((ST-0.24, ST-0.36, ST-0.48)):
    box(f'Shirt_Button{i}', (0.026, 0.012, 0.026), (0, -0.148, z), 'Shirt | buttons', 'torso', 'Aloha shirt', bev=0.008)
box('Shirt_Placket', (0.008, 0.008, ST-SB-0.22), (0, -0.147, (ST-0.22+SB)/2), 'Socket | deep shadow', 'torso', 'Aloha shirt', bev=0)
# neck vertebrae
for i in range(2):
    cyl(f'Neck_Vertebra{i}', 0.035, 0.035, (0,0.0,ST+0.005+i*0.04), (0,0.0,ST+0.03+i*0.04), 'Bone | warm ivory', 'torso', 'Neck (vertebrae)')
# print: big flat hibiscus + leaves, front, back, sides
FY = -0.146
flower('Print_F1', 0.075, (-0.15, FY, TORSO+0.30), (0,-1,0), 'Print | hibiscus crimson', 'torso', 'Aloha shirt')
flower('Print_F2', 0.065, (0.13, FY, TORSO+0.08), (0,-1,0), 'Print | hibiscus crimson', 'torso', 'Aloha shirt', 0.3)
leaf('Print_L1', (0.075,0.03), (-0.09, FY+0.001, TORSO+0.11), (0,-1,0), 35, 'torso', 'Aloha shirt')
leaf('Print_L2', (0.07,0.028), (0.17, FY+0.001, TORSO+0.34), (0,-1,0), -30, 'torso', 'Aloha shirt')
BY = 0.146
flower('Print_B1', 0.09, (0.07, BY, TORSO+0.30), (0,1,0), 'Print | hibiscus crimson', 'torso', 'Aloha shirt')
flower('Print_B2', 0.07, (-0.13, BY, TORSO+0.06), (0,1,0), 'Print | hibiscus crimson', 'torso', 'Aloha shirt', 0.4)
leaf('Print_L3', (0.08,0.03), (-0.12, BY-0.001, TORSO+0.33), (0,1,0), 25, 'torso', 'Aloha shirt')
leaf('Print_L4', (0.07,0.028), (0.14, BY-0.001, TORSO+0.05), (0,1,0), -40, 'torso', 'Aloha shirt')
for s in (-1,1):
    flower(f'Print_S{"LR"[s>0]}', 0.06, (s*0.251, 0.0, TORSO+0.18), (s,0,0), 'Print | hibiscus crimson', 'torso', 'Aloha shirt', 0.2)
    leaf(f'Print_SL{"LR"[s>0]}', (0.06,0.024), (s*0.252, 0.06, TORSO+0.36), (s,0,0), 60, 'torso', 'Aloha shirt')

# ---- arms (relaxed A-pose so every view reads)
SH = TORSO+0.34+0.10
for s in (-1,1):
    side = 'L' if s>0 else 'R'
    sh = Vector((s*0.27, 0, SH))
    dirv = Vector((s*math.sin(math.radians(14)), 0, -math.cos(math.radians(14))))
    el = sh + dirv*0.30; wr = el + dirv*0.27
    cyl(f'Sleeve.{side}', 0.085, 0.11, sh+dirv*(-0.04), sh+dirv*0.17, 'Shirt | lagoon teal', f'upper_arm.{side}', 'Shirt sleeve')
    flower(f'Print_Sleeve.{side}', 0.04, sh+dirv*0.07+Vector((s*0.1,0,0)), (s,0,0), 'Print | hibiscus crimson', f'upper_arm.{side}', 'Shirt sleeve')
    cyl(f'Humerus.{side}', 0.042, 0.036, sh+dirv*0.15, el, 'Bone | warm ivory', f'upper_arm.{side}', 'Arm bones')
    sph(f'Elbow.{side}', (0.055,0.055,0.055), el, 'Bone | warm ivory', f'forearm.{side}', 'Arm bones')
    for k in (-1,1):
        cyl(f'Forearm{k}.{side}', 0.024, 0.021, el+Vector((0,k*0.026,0)), wr+Vector((0,k*0.026,0)), 'Bone | warm ivory', f'forearm.{side}', 'Arm bones')
    sph(f'Wrist.{side}', (0.045,0.055,0.04), wr, 'Bone | warm ivory', f'hand.{side}', 'Hand')
    pc = wr + dirv*0.08
    box(f'Palm.{side}', (0.06, 0.13, 0.11), pc, 'Bone | warm ivory', f'hand.{side}', 'Hand', bev=0.018)
    for j,yy in enumerate((-0.045,-0.015,0.015,0.045)):
        a = pc + dirv*0.05 + Vector((0,yy,0))
        cyl(f'Finger_{j+1}.{side}', 0.016, 0.014, a, a+dirv*0.12, 'Bone | warm ivory', f'finger_{j+1}.{side}', 'Hand')
    a = pc + Vector((0,-0.075,0.01))
    cyl(f'Thumb.{side}', 0.017, 0.014, a, a+Vector((0,-0.035,-0.08)), 'Bone | warm ivory', f'thumb.{side}', 'Hand')

# ---- hips / shorts / legs
box('Shorts_Waist', (0.44, 0.27, 0.17), (0, 0, HIPS+0.02), 'Shorts | khaki', 'hips', 'Shorts (waist)', bev=0.04)
for s in (-1,1):
    side = 'L' if s>0 else 'R'
    hx = s*0.12
    cyl(f'Shorts_Leg.{side}', 0.115, 0.125, (hx,0,HIPS+0.02), (hx,0,HIPS-0.30), 'Shorts | khaki', f'thigh.{side}', 'Shorts leg')
    cyl(f'Shorts_Cuff.{side}', 0.128, 0.128, (hx,0,HIPS-0.29), (hx,0,HIPS-0.32), 'Shorts | seam', f'thigh.{side}', 'Shorts leg')
    box(f'Shorts_Pocket.{side}', (0.012, 0.11, 0.10), (hx+s*0.124, 0, HIPS-0.17), 'Shorts | seam', f'thigh.{side}', 'Shorts leg', bev=0.01)
    knee = Vector((hx,0,HIPS-0.37))
    cyl(f'Femur_Stub.{side}', 0.042, 0.042, (hx,0,HIPS-0.30), knee, 'Bone | warm ivory', f'thigh.{side}', 'Leg bones')
    sph(f'Knee.{side}', (0.065,0.062,0.055), knee, 'Bone | warm ivory', f'shin.{side}', 'Leg bones')
    ank = Vector((hx,0,0.11))
    cyl(f'Tibia.{side}', 0.048, 0.04, knee, ank, 'Bone | warm ivory', f'shin.{side}', 'Leg bones')
    sph(f'Ankle.{side}', (0.058,0.062,0.045), ank, 'Bone | warm ivory', f'foot.{side}', 'Foot bones')
    box(f'FootBones.{side}', (0.12, 0.21, 0.05), (hx, -0.07, 0.06), 'Bone | warm ivory', f'foot.{side}', 'Foot bones', bev=0.018)
    for j,xx in enumerate((-0.048,-0.024,0.0,0.024,0.048)):
        sph(f'Toe{j}.{side}', (0.016,0.026,0.017), (hx+xx, -0.185, 0.05), 'Bone | warm ivory', f'foot.{side}', 'Foot bones')
    box(f'Sandal_Sole.{side}', (0.16, 0.33, 0.035), (hx, -0.07, 0.018), 'Sandal | sole', f'foot.{side}', 'Sandal', bev=0.014)
    for k in (-1,1):
        box(f'Sandal_Strap{k}.{side}', (0.018, 0.13, 0.022), (hx+k*0.04, -0.11, 0.08), 'Sandal | strap', f'foot.{side}', 'Sandal', bev=0.005, rot=(0,0,k*-28))
    box(f'Sandal_Post.{side}', (0.016, 0.016, 0.05), (hx, -0.165, 0.055), 'Sandal | strap', f'foot.{side}', 'Sandal', bev=0)

bpy.ops.wm.save_as_mainfile(filepath='/workspace/grim-concepts/death/death_blockout.blend')
json.dump({o.name:[o['bone'],o['piece'],o.data.materials[0].name] for o in PARTS}, open('/workspace/death-work/parts.json','w'), indent=1)
print('BUILT', len(PARTS))
