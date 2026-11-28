RED SOUL BAT — FIREBALL VARIANT

Soul_Bat_Red.blend is the editable unrigged character. Its 95 mesh components,
shapes, UVs, floating spaces, refined mouth and parenting match the approved
Soul_Bat_Mouth_Refined model exactly. Only colors and attack metadata changed.
The red palette uses crimson skin and wing frames, scarlet wing membranes,
orange ember edges and hot amber eyes, with the recognizable ivory skull.

Soul_Bat_Red.glb contains 17 logical character meshes, embedded colors and UVs,
and Socket_Fireball_Muzzle. The separate jaw remains movable around local X;
+15 degrees opens it farther. No skeleton or skin weights have been added.

FIREBALL HANDOFF FOR CLAUDE
Socket_Fireball_Muzzle is attached to the skull at Blender world position
(0, -0.218, -0.035) m. The marker's LOCAL +Z points along the launch direction.
Soul_Bat_Red_Fireball.glb is a separate reusable modeled fireball with a hot
core, colored flame body and five flame tongues. Its asset forward is LOCAL
-Y. Align that -Y with the socket's +Z, then apply projectile movement in the
game. There are no external image textures. Emissive materials are embedded;
the game's bloom and effects settings determine the final glow.

Soul_Bat_Red_Attack_Preview.blend demonstrates the launch over frames 1–60
at 30 fps. The preview launches one fireball from the mouth and leaves the
character unrigged. Frame 18 is the rendered attack illustration. The base
character file keeps the reusable projectile library hidden in its own
collection, so the character silhouette remains identical to the source.

The preview is a Blender demonstration. Enemy AI, aiming, cooldown, travel
speed, damage, impact effects and lifetime still need to be connected to the
game engine. Claude can use the model, socket and projectile to implement it.

SCALE: 1.801 m wingspan; Blender Z up and front -Y. GLB uses standard
glTF coordinates and converts back when reimported into Blender.
CHARACTER: 127,090 triangles. FIREBALL: 6,264 triangles.
All meshes have UVs. Source geometry identity, jaw motion, muzzle orientation,
all ten wing openings, vertex colors, clean GLB imports and projectile launch
motion have been checked. See validation_report.json.

Engine LODs, collisions and final skeleton remain downstream production work.
