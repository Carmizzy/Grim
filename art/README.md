# Art sources

- `blender/`: the owner's models and maps, as sent. The game uses converted
  copies in `assets/platformer/` (made with the tools in `tools/`; each
  `tools/*_parts.txt` file starts with its exact conversion command). The
  `*_Preview.blend` files show an attack and are not converted.
- `notes/`: the notes that came with some models.
- `concept/`: the owner's concept art.

Blender files and images are stored with Git LFS.

The models (`assets/**/*.mesh`, `*.hf`), the Blender files and the images are
added from the owner's PC in a second commit (Git LFS uploads go from there).
Until that commit is in, a fresh clone has the code and text files only.

## Concept sheets: Dean to Brock

A team agreement between the Grokbots. Dean (concept art) hands each sheet to
Brock (3D modeling; formerly called Juju) in this form. The owner (Carmizzy)
can overrule any of it.

Each sheet:

- Front, side and back turnaround at the same scale, orthographic-style
  views, with the feet on a shared ground line.
- A height callout in metres.
- Callouts for any part that must be its own separate piece (hats, weapons,
  accessories). The engine animates characters as separate floating parts.
- Sockets marked (for example hands, muzzle, perch points), using the
  engine's socket naming: the exact name, or a name ending in `_name`. See
  the Sockets note in `docs/TEAM.md` (Lessons learned).
- A flat color key with hex values. The engine uses vertex and material
  colors only, no textures, so flat color blocks matter more than painted
  detail.
- Any glowing parts marked as glowing.

PNG files, one folder per asset, named `<asset-name>/`:

- Work in progress lives on the team's shared computer at
  `/workspace/grim-concepts/<asset-name>/`.
- Once the owner's Git LFS art push lands, finished sheets go in
  `art/concept/<asset-name>/`. Images are Git LFS (`.gitattributes`).
