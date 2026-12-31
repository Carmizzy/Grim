# Death v2 blockout: built FROM Grim_Reaper.blend (same rig, same part shapes), re-dressed as the
# approved tourist concept. Concept only, not a game asset.
import bpy, bmesh, math
from mathutils import Vector, Matrix, Quaternion
D = bpy.data
rig = D.objects['Grim_Rig']

def srgb_to_lin(c): return c/12.92 if c <= 0.04045 else ((c+0.055)/1.055)**2.4
def mat(name, hexs):
    m = D.materials.get(name) or D.materials.new(name)
    m.diffuse_color = (*[srgb_to_lin(int(hexs[i:i+2],16)/255) for i in (1,3,5)], 1)
    if m.use_nodes:
        for n in m.node_tree.nodes:
            if n.type=='BSDF_PRINCIPLED':
                n.inputs['Base Color'].default_value = m.diffuse_color
                n.inputs['Emission Strength'].default_value = 0.0
    return m
IVORY = D.materials['Bone | warm ivory']; HI = D.materials['Bone highlights and laces']
SHADOW = D.materials['Socket and hood | deep shadow']; CRIMSON = D.materials['Accent | reaper crimson']
TEAL = mat('Shirt | lagoon teal', '#22A3A6'); TEALD = mat('Shirt | lagoon teal seam', '#1A8285')
POLLEN = mat('Print | hibiscus pollen', '#FFC62E'); LEAF = mat('Print | palm leaf', '#1F7A4C')
KHAKI = mat('Shorts | khaki', '#C4A56B'); KHAKID = mat('Shorts | seam', '#9C8150')
SOLE = mat('Sandal | sole', '#5B3A22'); STRAP = mat('Sandal | strap', '#A8682F')
STRAW = mat('Hat | straw', '#DDB86C')
FRAME = mat('Shades | frame', '#141019'); LENS = mat('Shades | lens', '#1C2436')
GLOW_O = mat('Flame | blue fire outer', '#2F7BFF'); GLOW_C = mat('Flame | blue fire core', '#BFF1FF')

def setmat(o, m):
    o.data.materials.clear(); o.data.materials.append(m)
    for p in o.data.polygons: p.material_index = 0
def delete(prefixes):
    for o in list(D.objects):
        if o.type=='MESH' and any(o.name.startswith(p) for p in prefixes): D.objects.remove(o)
def recolor(prefixes, m):
    for o in D.objects:
        if o.type=='MESH' and any(o.name.startswith(p) for p in prefixes): setmat(o, m)

# ---------- strip Grim's clothing details, keep his part shapes ----------
for n in ('REFERENCE_Approved_TPose',):
    if n in D.objects: D.objects.remove(D.objects[n])
delete(['Eye_Flame','Head_Beanie','Beanie_Rib','Head_Hood','Head_LiningStitch','ChestBadge','Drawstring',
        'Zipper','Pocket_','Shoulder_RedPanel','Forearm_RedSlash','Hips_RedDart','Leg_ShinRedSlash',
        'BonePattern','Wrist_RedBand','Wrist_GrayCuff','Wrist_BlackCuff','Wrist_StitchRing','Collar_Piping',
        'Sneaker_','Hem_FineRib','Leg_ShinTailoredSeam','Leg_ShinTopInset','Leg_ThighTopInset','Torso_NeckInterior'])
# shirt = Grim's hoodie volume, sleeves, collar
recolor(['Torso_Hoodie','Collar.','UpperArm_ShortSleeve'], TEAL)
recolor(['Torso_RibbedHem','UpperArm_Hem'], TEALD)
# shorts = Grim's pants + thigh pieces
recolor(['Hips_Pants','Hips_WaistInterior','Leg_Thigh.'], KHAKI)
recolor(['Hips_ContrastWaistband','Leg_ThighLowerRim','Leg_ThighUpperRim','Leg_ThighSideSeam','Leg_ThighTailoredSeam'], KHAKID)
# bare bone = Grim's forearm / glove / shin chunks in ivory (same visual weight)
recolor(['Forearm_FloatingSleeve','Hand_GlovePalm','Glove_','Leg_Shin.'], IVORY)
recolor(['Forearm_ElbowRim','Leg_ShinUpperRim'], HI)

delete(['Hips_Pants','Hips_WaistInterior'])
for o in D.objects:
    if o.type=='MESH' and o.name.startswith('Leg_Thigh'):
        c = sum((v.co for v in o.data.vertices), Vector())/len(o.data.vertices)
        o.data.transform(Matrix.Translation(c) @ Matrix.Diagonal((1.28,1.4,1,1)) @ Matrix.Translation(-c))
# ---------- helpers for new parts (rigid, riding one bone each, like the converter wants) ----------
def bind(o, bone, m):
    setmat(o, m)
    o.parent = rig; o.matrix_parent_inverse = rig.matrix_world.inverted()
    vg = o.vertex_groups.new(name=bone); vg.add(list(range(len(o.data.vertices))), 1.0, 'REPLACE')
    md = o.modifiers.new('Armature','ARMATURE'); md.object = rig
    return o
def finish(o, bev=0.0, seg=3, smooth=True):
    if bev:
        md = o.modifiers.new('bev','BEVEL'); md.width=bev; md.segments=seg; md.limit_method='ANGLE'
        # bevel must come before armature
        bpy.context.view_layer.objects.active = o
        while o.modifiers[0].name != 'bev': bpy.ops.object.modifier_move_up(modifier='bev')
    if smooth:
        for p in o.data.polygons: p.use_smooth = True
    return o
def box(name, size, loc, bone, m, bev=0.02, rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=[math.radians(a) for a in rot])
    o = bpy.context.object; o.name = name; o.scale = size; bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bind(o, bone, m); return finish(o, bev, smooth=False)
def sph(name, size, loc, bone, m, rot=(0,0,0)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1, location=loc, rotation=[math.radians(a) for a in rot])
    o = bpy.context.object; o.name = name; o.scale = size; bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bind(o, bone, m); return finish(o)
def cyl(name, r1, r2, p1, p2, bone, m, bev=0.012, verts=40):
    p1, p2 = Vector(p1), Vector(p2); d = p2-p1
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r1, radius2=r2, depth=d.length, location=(p1+p2)/2)
    o = bpy.context.object; o.name = name
    o.rotation_mode='QUATERNION'; o.rotation_quaternion = d.to_track_quat('Z','Y')
    bind(o, bone, m); return finish(o, bev)
def flat_shape(name, radfn, r, loc, normal, bone, m, thick=0.012, spin=0.0, N=72):
    bm = bmesh.new()
    vs = [bm.verts.new((radfn(2*math.pi*i/N)*r*math.cos(2*math.pi*i/N), radfn(2*math.pi*i/N)*r*math.sin(2*math.pi*i/N), 0)) for i in range(N)]
    f = bm.faces.new(vs); ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    for v in [e for e in ext['geom'] if isinstance(e, bmesh.types.BMVert)]: v.co.z += thick
    me = D.meshes.new(name); bm.to_mesh(me); bm.free()
    o = D.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    q = Vector(normal).to_track_quat('Z','Y') @ Quaternion((0,0,1), spin)
    o.matrix_world = Matrix.Translation(loc) @ q.to_matrix().to_4x4()
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bind(o, bone, m); return finish(o, thick*0.45, 2)
hibiscus = lambda t: 0.58 + 0.42*abs(math.cos(2.5*t))
leafshape = lambda t: 1.0
def surface(objname, origin, direction):
    o = D.objects[objname]; dg = bpy.context.evaluated_depsgraph_get(); ev = o.evaluated_get(dg)
    inv = ev.matrix_world.inverted()
    ok, loc, nor, idx = ev.ray_cast(inv @ Vector(origin), (inv.to_3x3() @ Vector(direction)).normalized())
    assert ok, (objname, origin)
    return ev.matrix_world @ loc, (ev.matrix_world.to_3x3() @ nor).normalized()
def flower(name, objname, origin, direction, r, bone, spin=0.0):
    p, n = surface(objname, origin, direction)
    flat_shape(name, hibiscus, r, p + n*0.002, n, bone, CRIMSON, 0.012, spin)
    flat_shape(name+'_Pollen', leafshape, r*0.24, p + n*0.012, n, bone, POLLEN, 0.008)
def leaf(name, objname, origin, direction, size, ang, bone):
    p, n = surface(objname, origin, direction)
    o = flat_shape(name, leafshape, 1.0, p + n*0.002, n, bone, LEAF, 0.01, math.radians(ang))
    o.data.transform(Matrix.Translation(p) @ (Vector(n).to_track_quat('Z','Y') @ Quaternion((0,0,1), math.radians(ang))).to_matrix().to_4x4()
                     @ Matrix.Diagonal((size[0], size[1], 1, 1)) @ (Vector(n).to_track_quat('Z','Y') @ Quaternion((0,0,1), math.radians(ang))).to_matrix().to_4x4().inverted() @ Matrix.Translation(-p))
    return o

# ---------- head_float: Grim's skull + sunglasses + blue fire + hat ----------
EYE_Z = 1.795
for s in (-1,1):
    p,_ = surface('Head_Skull', (s*0.065,-0.6,EYE_Z), (0,1,0))
    print('skull front at eye', s, tuple(round(x,3) for x in p))
p,_ = surface('Head_Skull', (0.0,-0.6,1.86), (0,1,0)); BROW_Y = p.y
LY = min(BROW_Y, -0.13) - 0.025   # lens plane, just in front of the brow
print('BROW_Y', BROW_Y, 'LY', LY)
for s, side in ((-1,'R'),(1,'L')):
    box(f'Shades_Rim.{side}', (0.122, 0.022, 0.092), (s*0.064, LY+0.006, EYE_Z), 'head_float', FRAME, bev=0.03)
    box(f'Shades_Lens.{side}', (0.100, 0.016, 0.072), (s*0.064, LY-0.004, EYE_Z), 'head_float', LENS, bev=0.024)
    box(f'Shades_Temple.{side}', (0.018, 0.17, 0.02), (s*0.135, LY+0.09, EYE_Z+0.025), 'head_float', FRAME, bev=0.006)
    # small blue fire ball + a little flame lick, sitting just in front of the lens (engine has no see-through glass)
    ex, ez, ey = s*0.064, EYE_Z-0.004, LY-0.02
    sph(f'Eye_BlueFire.{side}', (0.021, 0.01, 0.021), (ex, ey, ez), 'head_float', GLOW_O)
    sph(f'Eye_BlueFireTip.{side}', (0.014, 0.006, 0.02), (ex+s*0.002, ey, ez+0.017), 'head_float', GLOW_O)
    sph(f'Eye_BlueFireCore.{side}', (0.0095, 0.005, 0.0095), (ex, ey-0.007, ez-0.002), 'head_float', GLOW_C)
box('Shades_Bridge', (0.05, 0.02, 0.02), (0, LY+0.004, EYE_Z+0.02), 'head_float', FRAME, bev=0.006)
HZ = 1.90
cyl('Hat_Crown', 0.152, 0.138, (0,-0.045,HZ), (0,-0.045,HZ+0.12), 'head_float', STRAW, bev=0.03)
cyl('Hat_Band', 0.156, 0.150, (0,-0.045,HZ+0.002), (0,-0.045,HZ+0.04), 'head_float', CRIMSON, bev=0.01)
cyl('Hat_Brim', 0.27, 0.16, (0,-0.045,HZ-0.04), (0,-0.045,HZ+0.004), 'head_float', STRAW, bev=0.012)

# ---------- torso: open collar with chunky ribs, buttons, big flat print ----------
p,_ = surface('Torso_Hoodie', (0,-0.6,1.36), (0,1,0)); FY = p.y
bm = bmesh.new()
pts = [(-0.085, 1.475), (0.085, 1.475), (0.0, 1.29)]
vs = [bm.verts.new((x, 0, z)) for x,z in pts]; f = bm.faces.new(vs)
ext = bmesh.ops.extrude_face_region(bm, geom=[f])
for v in [e for e in ext['geom'] if isinstance(e,bmesh.types.BMVert)]: v.co.y -= 0.012
me = D.meshes.new('Shirt_CollarOpening'); bm.to_mesh(me); bm.free()
o = D.objects.new('Shirt_CollarOpening', me); bpy.context.scene.collection.objects.link(o)
o.location = (0, FY-0.004, 0); bpy.context.view_layer.objects.active=o; o.select_set(True); bpy.ops.object.transform_apply(location=True)
bind(o, 'torso', SHADOW)
for i,(w,z) in enumerate(((0.12,1.44),(0.085,1.395),(0.05,1.35))):
    box(f'Rib_{i}', (w, 0.02, 0.03), (0, FY-0.012, z), 'torso', IVORY, bev=0.012)
box('Rib_Sternum', (0.03, 0.022, 0.13), (0, FY-0.014, 1.40), 'torso', IVORY, bev=0.012)
for i,z in enumerate((1.25, 1.16, 1.07)):
    p,n = surface('Torso_Hoodie', (0,-0.6,z), (0,1,0))
    cyl(f'Shirt_Button{i}', 0.014, 0.014, p, p+n*0.012, 'torso', HI, bev=0.004)
p,_ = surface('Torso_Hoodie', (0,-0.6,1.15), (0,1,0))
box('Shirt_Placket', (0.008, 0.01, 0.26), (0, p.y-0.002, 1.15), 'torso', TEALD, bev=0)
F=(0,1,0); Bk=(0,-1,0)
flower('Print_F1', 'Torso_Hoodie', (-0.12,-0.6,1.26), F, 0.06, 'torso', 0.2)
flower('Print_F2', 'Torso_Hoodie', (0.12,-0.6,1.08), F, 0.055, 'torso', 0.9)
leaf('Print_L1', 'Torso_Hoodie', (-0.10,-0.6,1.09), F, (0.06,0.024), 35, 'torso')
leaf('Print_L2', 'Torso_Hoodie', (0.13,-0.6,1.30), F, (0.055,0.022), -30, 'torso')
flower('Print_B1', 'Torso_Hoodie', (0.06,0.6,1.28), Bk, 0.075, 'torso', 0.5)
flower('Print_B2', 'Torso_Hoodie', (-0.11,0.6,1.08), Bk, 0.06, 'torso', 0.1)
leaf('Print_L3', 'Torso_Hoodie', (-0.11,0.6,1.32), Bk, (0.065,0.025), 25, 'torso')
leaf('Print_L4', 'Torso_Hoodie', (0.12,0.6,1.08), Bk, (0.06,0.024), -40, 'torso')
for s, side in ((-1,'R'),(1,'L')):
    flower(f'Print_S.{side}', 'Torso_Hoodie', (s*0.6,0.0,1.15), (-s,0,0), 0.05, 'torso', 0.3)
    flower(f'Print_Sleeve.{side}', f'UpperArm_ShortSleeve.{side}', (s*0.30,-0.6,1.37), F, 0.045, f'upper_arm.{side}', 0.7)
    leaf(f'Print_SleeveLeaf.{side}', f'UpperArm_ShortSleeve.{side}', (s*0.29,0.0,1.8), (0,0,-1), (0.05,0.02), 10, f'upper_arm.{side}')

box('Shorts_Waist', (0.40, 0.21, 0.19), (0, 0, 0.84), 'hips', KHAKI, bev=0.06)
for s_ in (-1,1):
    box(f'Shorts_Pocket.{"RL"[s_>0]}', (0.012, 0.11, 0.11), (s_*0.237, 0, 0.66), 'thigh.'+"RL"[s_>0], KHAKID, bev=0.01)
# ---------- bare chunky bone bits between the parts ----------
for s, side in ((-1,'R'),(1,'L')):
    # elbow knob between sleeve and forearm chunk, wrist knobs (cartoon bone ends) at the forearm's far end
    sph(f'Elbow_Knob.{side}', (0.045,0.055,0.055), (s*0.445,0,1.34), f'forearm.{side}', IVORY)
    for k in (-1,1):
        sph(f'Wrist_Knob{k}.{side}', (0.04,0.042,0.042), (s*0.84,k*0.032,1.34), f'forearm.{side}', IVORY)
    # knee knob between shorts and shin chunk
    sph(f'Knee_Knob.{side}', (0.07,0.065,0.042), (s*0.157,0,0.515), f'shin.{side}', IVORY)
    for k in (-1,1):
        sph(f'Ankle_Knob{k}.{side}', (0.042,0.045,0.04), (s*0.157+k*0.032,0,0.27), f'shin.{side}', IVORY)
    # foot: chunky bone foot + toes + flip-flop (Grim's sneaker footprint, x .07-.25, y -.37-.07)
    fx = s*0.16
    box(f'Foot_Bone.{side}', (0.16, 0.30, 0.12), (fx, -0.13, 0.12), f'foot.{side}', IVORY, bev=0.05)
    sph(f'Foot_Heel.{side}', (0.08,0.08,0.075), (fx, 0.0, 0.13), f'foot.{side}', IVORY)
    for j,xx in enumerate((-0.056,-0.028,0.0,0.028,0.056)):
        sph(f'Foot_Toe{j}.{side}', (0.021,0.032,0.03), (fx+xx, -0.30, 0.09), f'foot.{side}', IVORY)
    box(f'Sandal_Sole.{side}', (0.20, 0.45, 0.055), (fx, -0.15, 0.032), f'foot.{side}', SOLE, bev=0.024)
    for k in (-1,1):
        box(f'Sandal_Strap{k}.{side}', (0.028, 0.17, 0.035), (fx+k*0.05, -0.17, 0.18), f'foot.{side}', STRAP, bev=0.012, rot=(0,0,k*-26))
    box(f'Sandal_Post.{side}', (0.026, 0.026, 0.12), (fx, -0.245, 0.12), f'foot.{side}', STRAP, bev=0.008)

HEAD_SCALE = 1.18   # DEAN'S CALL: Grim's skull, scaled up because Death has no hood to bulk his head
piv = Vector((0,0,1.64))
for o in D.objects:
    if o.type=='MESH' and o.vertex_groups and o.vertex_groups[0].name in ('head_float','jaw'):
        mw = o.matrix_world; inv = mw.inverted()
        o.data.transform(inv @ Matrix.Translation(piv) @ Matrix.Scale(HEAD_SCALE,4) @ Matrix.Translation(-piv) @ mw)
# thumbs/fingers are Grim's glove shapes (recolored); palms too. Done.
bpy.ops.wm.save_as_mainfile(filepath='/workspace/grim-concepts/death/death_blockout_v2.blend')
print('BUILT v2')
