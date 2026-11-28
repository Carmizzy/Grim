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
