import bpy, math, sys
from mathutils import Vector
sc = bpy.context.scene
sc.render.engine = 'BLENDER_WORKBENCH'
sh = sc.display.shading
sc.render.resolution_x = 1000; sc.render.resolution_y = 1000
sc.view_settings.view_transform = 'Standard'; sc.view_settings.exposure = 0.35
world = bpy.data.worlds.new('w'); sc.world = world
sc.render.film_transparent = True
OS = 2.3; CZ = 1.05
cam = bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale = OS
co = bpy.data.objects.new('cam', cam); sc.collection.objects.link(co); sc.camera = co
views = {'front':((0,-6,CZ),(90,0,0)), 'side':((6,0,CZ),(90,0,90)), 'back':((0,6,CZ),(90,0,180)),
         'threequarter':((-4.2,-4.2,CZ),(90,0,-45)),
         'headfront':((0,-6,1.72),(90,0,0)), 'headside':((6,0,1.72),(90,0,90)), 'head34':((-4.2,-4.2,1.72),(90,0,-45))}
orig = {m.name: tuple(m.diffuse_color) for m in bpy.data.materials}
for name,(loc,rot) in views.items():
    cam.ortho_scale = 0.70 if name.startswith('head') else OS
    sc.render.resolution_x = sc.render.resolution_y = (1000 if name.startswith('head') else 1610)
    co.location = loc; co.rotation_euler = [math.radians(a) for a in rot]
    for mode in ('color','mask'):
        if mode=='color':
            sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_object_outline=True; sh.object_outline_color=(0.02,0.015,0.03)
            sh.show_cavity=True; sh.cavity_type='WORLD'
            for m in bpy.data.materials: m.diffuse_color = orig[m.name]
        else:
            sh.light='FLAT'; sh.color_type='MATERIAL'; sh.show_object_outline=False; sh.show_cavity=False
            for m in bpy.data.materials:
                m.diffuse_color = (1,1,1,1) if 'core' in m.name else ((0.214,0.214,0.214,1) if m.name.startswith('Glow') else (0,0,0,1))
        sc.render.filepath = f'/workspace/death-work/r_{name}_{mode}.png'
        bpy.ops.render.render(write_still=True)
for m in bpy.data.materials: m.diffuse_color = orig[m.name]
