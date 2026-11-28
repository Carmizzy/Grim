RED SOUL GOBLIN — HAND-CAST FIREBALL VARIANT

Open Soul_Goblin_Red.blend in Blender 4.4 or newer. The 132 approved mesh
components, local geometry, UVs and crouched pose are preserved. The skin,
crown and ears are red, with brighter fiery fissures. Bone, claws, wraps and
clothing retain the original design. The model remains unrigged for Claude.

HAND CASTING
Fireballs originate from the raised LEFT PALM (the hand on the viewer's right
in the front view). There is no mouth-launch marker.
HandCast_Assembly.L is a new unrigged helper at the wrist; its children are
the ten existing left-hand components and Socket_Fireball_Palm.L. Moving or
rotating it moves the hand, fingers, claws and spell marker together. Adding
this parent hierarchy preserves the original world pose and mesh geometry.

Socket_Fireball_Palm.L sits just outside the palm surface, at Blender world
(0.4461, -0.1481, 0.8851) m. Its LOCAL +Z is the firing direction:
(0.5001, -0.8602, 0.1000) in Blender world space at rest. Attach the
marker to the left-hand bone when adding the final animation skeleton.

Soul_Goblin_Red_Fireball.glb reuses the established red-enemy projectile. Its
own asset forward is LOCAL -Y: align that -Y with the marker's +Z. Suggested
full projectile scale is 1.2. Spawn an independent projectile at the
marker, then apply aiming, velocity and collision in the game engine.

Soul_Goblin_Red_Attack_Preview.blend shows the charge and release over frames
1–60 at 30 fps. Frame 1 begins at the palm marker; the fireball charges near
the hand, then launches forward and outward. Frame 18 is the attack render.
Only the spell is animated; the original character pose is preserved.
The base file hides the reusable projectile library in a separate collection.

This is a Blender attack demonstration. Claude still needs to implement
gameplay aiming, cooldown, speed, damage, hit effects and projectile lifetime.
Engine bloom settings control the final emissive glow.

JAW: Head_LowerJaw remains separate, with teeth, tongue and lining following.
Rotate LOCAL X +15 degrees to open farther; Alt+R restores rest. Head_Assembly
moves the head, ears, crown and jaw. SoulGoblin_Model_Root moves the whole model.

EXPORT: Soul_Goblin_Red.glb contains 16 anatomical meshes, with its jaw parented
to the head and its palm marker parented to the left-hand mesh. Materials,
eye vertex colors and UVs are embedded. No external image textures are needed.
Blender uses meters, Z up and front -Y. GLB converts to glTF coordinates and back.

GEOMETRY: 235,526 source triangles; 235,524 character export
triangles; 6,264 fireball triangles. This is the detailed model;
skeleton, weights, LODs, collision meshes and game performance work remain.

Validation covers unchanged source geometry/UVs and pose, hand-marker parenting
and movement, launch origin and direction, jaw movement, GLB import, counts,
dimensions, UVs, finite non-degenerate faces, colors, projectile integrity and
preview motion. See validation_report.json and model_manifest.json.
