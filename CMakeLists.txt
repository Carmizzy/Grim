cmake_minimum_required(VERSION 3.24)
project(GameEngine CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- Engine core: plain C++, no graphics. Everything here is unit tested.
add_library(engine_core STATIC
  engine/core/engine.cpp
  engine/core/datafile.cpp
  engine/core/collision.cpp
  engine/core/character.cpp
  engine/core/partanim.cpp
  engine/core/mesh.cpp
  engine/core/rig_model.cpp
  engine/core/particles.cpp)

# --- The Reaper game's logic. Uses only the core, so it is testable too.
add_library(reaper_game STATIC games/platformer/reaper_scene.cpp games/platformer/hara.cpp
            games/platformer/enemies.cpp games/platformer/scene_draw.cpp games/platformer/horde.cpp)
target_link_libraries(reaper_game PUBLIC engine_core)

# --- Automated tests (no window needed).
add_executable(core_tests tests/core_tests.cpp)
target_link_libraries(core_tests PRIVATE reaper_game)
target_compile_definitions(core_tests PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")

# --- Animation preview tool: draws a rig's animation to an image file, no window.
#     rig_preview <rig.txt> <anim> <out.ppm> [yaw degrees] [times...]
add_executable(rig_preview tools/rig_preview.cpp)
target_link_libraries(rig_preview PRIVATE engine_core)

# --- Scene preview tool: runs the game with scripted input and saves frames.
#     scene_preview <assets/platformer> <hurt|roll|kinds|hit|platform> <out prefix>
add_executable(scene_preview tools/scene_preview.cpp)
target_link_libraries(scene_preview PRIVATE reaper_game)

# --- The playable game. Downloads raylib (window, graphics, controller) on first build.
option(BUILD_GAME "Build the playable game (downloads raylib)" ON)
if(BUILD_GAME)
  include(FetchContent)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(raylib)

  add_executable(grim
    games/platformer/main.cpp
    engine/platform/raylib_platform.cpp)
  target_link_libraries(grim PRIVATE reaper_game raylib)
  # Point the game at the assets in the source folder so edits show up live.
  target_compile_definitions(grim PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")
endif()
