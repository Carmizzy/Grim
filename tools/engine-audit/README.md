# Engine audit measurement tools

Run all commands below from the repository root. Both tools read the actual assets, so download them with Git LFS first (`git lfs pull`); Git LFS pointer files cannot be measured.

## Mesh statistics

Requires Python 3, with no extra packages.

```sh
python3 tools/engine-audit/meshstat.py
```

Prints the size, format version, part count, and triangle counts for the full mesh and each detail level of every `assets/**/*.mesh` file.

## Load time and peak memory

Linux only, because it reads peak memory from `/proc/self/status`. Requires CMake and a C++17 compiler.

```sh
cmake -S . -B build -DBUILD_GAME=OFF -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"
cmake --build build --target reaper_game -j8
c++ -std=c++17 -Wall -Wextra -Wpedantic -O3 -DNDEBUG -I. tools/engine-audit/loadtime.cpp \
  build/libreaper_game.a build/libengine_core.a -pthread -o build/loadtime
build/loadtime assets/platformer deaths_bungalow.txt
build/loadtime assets/platformer the_cell.txt
```

Always pass both arguments: the assets directory and the level file (an empty second argument uses the default level). The program loads the scene, runs one frame, and prints peak resident memory (`VmHWM`) and elapsed seconds. Loading used about 2 GB of RAM in the original audit.

See the [engine audit](../../docs/engine-audit/README.md).
