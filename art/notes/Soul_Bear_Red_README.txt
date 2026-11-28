RED SOUL BEAR - TWIN BACK FIREBALL VARIANT

Soul_Bear_Red.blend is the independent red model. All 157 source
mesh geometries, UVs and world poses match the original Soul Bear. The skin,
crown and ears are red, with brighter molten fissures. Bone details and claws
retain the original design. The model remains unrigged for Claude.

MAIN ATTACKS
Forward charge into a bite, and heavy left/right paw slashes. The original
Head_LowerJaw and Forepaw_Assembly.L/R remain independently movable. Bite
and claw markers guide the final attack-volume placement; see original README.

RED SPECIAL: EXACTLY TWO FIREBALLS FROM HIS BACK DURING THE CHARGE
Socket_BackFireball.L and Socket_BackFireball.R sit on opposite sides of the
dorsal spine, just above the shoulder hump. Source markers follow the full
model root during charging. Exported markers are parented to the torso mesh.
Attach them to the upper-spine/torso bone when adding the final skeleton.

Each marker's LOCAL +Z is its firing direction. Both point forward, upward
and slightly outward to clear the bear's skull and back spines. The manifest
records precise rest positions and axes. These are back launchers; the red
special does not fire from his mouth.

Soul_Bear_Red_Fireball.glb is the established red-enemy projectile. Its own
forward is LOCAL -Y; align that -Y with a socket's +Z. Suggested scale is 2.2.
Spawn one independent projectile at each marker at the charge attack event.
The main model file hides a reusable projectile library in its own collection.

Soul_Bear_Red_Charge_Preview.blend demonstrates the attack timing across frames
1-60 at 30 fps. The bear starts charging at frame 8. Exactly two fireballs
release together at frame 18, one from each back marker. They travel forward,
upward and outward independently while the bear continues its charge. Frame
28 is the main preview render; frame 20 is the rear launch-detail render.

This is an unrigged blocking preview: the bear's root translates forward and
the projectiles move. It does not include a final skeletal running cycle or
finished bite/slash animation. Claude still needs to implement those plus
attack AI, aiming, cooldowns, velocity, damage, collision and hit effects.

JAW: Head_LowerJaw rotates at the rear hinge. Lower teeth, tongue and lining
follow it. Local X +15 degrees opens farther; Alt+R restores the rest pose.
Head_Assembly moves the head, rounded ears, crown and complete jaw.
Forepaw_Assembly.L/R moves each forepaw and its claws. The model root moves all.

EXPORT: Soul_Bear_Red.glb has 16 logical meshes, its movable jaw parented to
the head, bite/slash markers and exactly two dorsal launch markers. Materials,
eye vertex colors and UVs are embedded; no external textures are required.
Meters, Blender Z up, front -Y, feet at Z=0. Standard glTF coordinate conversion.

GEOMETRY: 399,142 source triangles, 399,142 character
export triangles, 6,264 reusable projectile triangles. This is the
detailed model; skeleton, weights, LODs, collision and engine tuning remain.

Validation checks unchanged geometry/UVs/pose; clean character/projectile GLB
imports; jaw movement; UVs, counts, dimensions and eye colors; two back marker
positions, directions and torso attachment; marker independence from jaw;
clear initial firing paths; synchronized launch from the moving back markers;
forward charge translation; projectile directions. See validation_report.json.
