import bpy, math, sys
from mathutils import Matrix, Vector
args = sys.argv[sys.argv.index('--')+1:]
tag, pose = args[0], args[1]   # pose: 'T' or 'A'
D=bpy.data; sc=bpy.context.scene
for o in list(D.objects):
    if o.type in ('LIGHT','CAMERA') or o.name.startswith('Studio') or o.name.startswith('REFERENCE'): D.objects.remove(o)
rig = D.objects['Grim_Rig']
if pose=='A':
    bpy.context.view_layer.update()
    for side,ang in (('R',-68),('L',68)):
        pb = rig.pose.bones['upper_arm.'+side]
        h = pb.bone.head_local
        R = Matrix.Translation(h) @ Matrix.Rotation(math.radians(ang),4,'Y') @ Matrix.Translation(-h)
        pb.matrix = R @ pb.bone.matrix_local
        bpy.context.view_layer.update()
sc.render.engine='BLENDER_WORKBENCH'; sh=sc.display.shading
sc.view_settings.view_transform='Standard'; sc.view_settings.exposure=0.35
sc.world = D.worlds.new('w'); sc.render.film_transparent=True
cam=D.cameras.new('c'); cam.type='ORTHO'
co=D.objects.new('cam',cam); sc.collection.objects.link(co); sc.camera=co
views={'front':((0,-6,1.05),(90,0,0)),'side':((6,0,1.05),(90,0,90)),'back':((0,6,1.05),(90,0,180)),
       'threequarter':((-4.2,-4.2,1.05),(90,0,-45)),
       'headfront':((0,-6,1.80),(90,0,0)),'headside':((6,0,1.80),(90,0,90)),'head34':((-4.2,-4.2,1.80),(90,0,-45))}
only = args[2].split(',') if len(args)>2 else list(views)
orig={m.name:tuple(m.diffuse_color) for m in D.materials}
for name in only:
    loc,rot = views[name]
    head = name.startswith('head')
    cam.ortho_scale = 0.74 if head else (2.3 if pose=='A' else 2.9)
    sc.render.resolution_x = sc.render.resolution_y = (1000 if head else (1610 if pose=='A' else 2030))
    co.location=loc; co.rotation_euler=[math.radians(a) for a in rot]
    for mode in ('color','mask'):
        if mode=='color':
            sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_object_outline=True; sh.object_outline_color=(0.02,0.015,0.03)
            sh.show_cavity=True; sh.cavity_type='WORLD'
            for m in D.materials: m.diffuse_color=orig[m.name]
        else:
            sh.light='FLAT'; sh.show_object_outline=False; sh.show_cavity=False
            for m in D.materials:
                m.diffuse_color=(1,1,1,1) if 'blue fire core' in m.name else ((0.214,0.214,0.214,1) if 'blue fire' in m.name else (0,0,0,1))
        sc.render.filepath=f'/workspace/death-work/v2/{tag}_{name}_{mode}.png'
        bpy.ops.render.render(write_still=True)
