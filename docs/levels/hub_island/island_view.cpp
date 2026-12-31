// Scratch tool (not in the repo): renders the hub from chosen cameras and times Grim's runs.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <memory>
#include <vector>
#include <string>
#include "engine/core/engine.h"
#include "games/platformer/reaper_scene.h"
#include "tools/soft_renderer.h"
using namespace preview;
int main(int argc, char** argv) {
    Engine e;
    auto owned = std::make_unique<ReaperScene>(argv[1], "");
    ReaperScene* g = owned.get();
    e.push(std::move(owned));
    Input in;
    const float dt = 1.0f / 120.0f;
    for (int i = 0; i < 60; ++i) e.frame(dt, in);
    std::string out = argv[2];
    std::printf("spawn pos %.2f %.2f %.2f half %.2f %.2f %.2f; cam fov %.1f dist %.1f pitch %.2f\n", g->player.pos.x, g->player.pos.y, g->player.pos.z, g->player.half.x, g->player.half.y, g->player.half.z, g->camera.fov, g->camera.distance, g->camera.pitch);
    int W = 960, H = 600;
    SoftRenderer r(W, H);
    g->lodPixels = 0;
    auto shot = [&](const char* name) {
        for (int i = 0; i < 30; ++i) e.frame(dt, in);
        r.clearFrame(); e.draw(r);
        r.writePPM((out + name + ".ppm").c_str());
        std::printf("wrote %s\n", name);
    };
    auto place = [&](float x, float z, float yaw, float pitch, float dist, float fov) {
        g->player.pos.x = x; g->player.pos.z = z; g->player.pos.y = 3.0f; g->player.vel = Vec3(0,0,0);
        g->camera.yaw = yaw; g->camera.pitch = pitch; g->camera.distance = dist; g->camera.fov = fov;
        g->camera.maxPitch = 1.5f;
    };
    std::string mode = argv[3];
    if (mode == "views") {
        // game default camera at spawn, facing different ways
        place(2, 0.5f, 0.0f, 0.35f, 9.0f, 55); shot("player_spawn_default");
        place(2, 0.5f, 3.14f, 0.2f, 9.0f, 55); shot("player_spawn_toward_dock");
        place(-8, 2, 1.57f, 0.2f, 9.0f, 55); shot("player_west_plaza");
        // overviews
        g->world.ground = Heightfield();  // overview only: no camera collision
        place(0.5f, 2.5f, 0.0f, 1.5f, 85.0f, 55); shot("overview_top");
        place(0.5f, 2.5f, 0.0f, 0.75f, 80.0f, 55); shot("overview_south_looking_north");
        place(0.5f, 2.5f, 3.14f, 0.75f, 80.0f, 55); shot("overview_north_looking_south");
        place(0.5f, 2.5f, 1.57f, 0.75f, 80.0f, 55); shot("overview_east_looking_west");
        place(19, 14, 3.9f, 0.2f, 9.0f, 55); shot("player_near_dock");
        place(-12, 0, 1.0f, 0.5f, 25.0f, 55); shot("mid_west_wide");
    } else if (mode == "dockviews") {
        place(21.5f, 19.3f, 0.855f, 0.3f, 9.0f, 55); g->player.pos.y = 1.9f; g->player.facing = 229.0f * 3.14159265f / 180.0f;
        shot("dock_spawn_view_facing_island");
        g->world.ground = Heightfield();
        place(21.5f, 19.3f, 0.855f, 0.9f, 28.0f, 55); shot("dock_spawn_view_high");
    } else if (mode == "run") {
        // follow waypoints (x z per line in file argv[4]) from the spawn at full run
        std::vector<std::pair<float,float>> wp; { FILE* f = std::fopen(argv[4], "r"); float a, b; while (std::fscanf(f, "%f %f", &a, &b) == 2) wp.push_back({a, b}); std::fclose(f); }
        g->godMode = true;
        if (argc > 6) { place(std::atof(argv[5]), std::atof(argv[6]), 0.855f, 0.35f, 9, 55); g->player.pos.y = 1.9f; g->player.facing = 229.0f * 3.14159265f / 180.0f; }
        else { place(2, 0.5f, 0, 0.35f, 9, 55); g->player.pos.y = 1.7f; }
        for (int i = 0; i < 120; ++i) e.frame(dt, in);
        std::printf("start (%.2f,%.2f,%.2f) level %s\n", g->player.pos.x, g->player.pos.y, g->player.pos.z, g->levelFile().c_str());
        float t = 0, dist = 0; Vec3 prev = g->player.pos; size_t k = 0; bool jumped = false;
        for (int i = 0; i < 120 * 60; ++i) {
            Vec3 p = g->player.pos;
            while (k + 1 < wp.size() && std::hypot(wp[k].first - p.x, wp[k].second - p.z) < 0.8f) ++k;
            float dx = wp[k].first - p.x, dz = wp[k].second - p.z;
            if (k + 1 == wp.size() && std::hypot(dx, dz) < 0.6f) break;
            g->camera.yaw = std::atan2(-dx, -dz);
            in.moveX = 0; in.moveY = 1;
            e.frame(dt, in);
            Vec3 q = g->player.pos;
            if (std::hypot(q.x - prev.x, q.z - prev.z) > 2.0f) { std::printf("teleport (portal) at t=%.2f s\n", t); jumped = true; break; }
            t += dt; dist += std::hypot(q.x - prev.x, q.z - prev.z); prev = q;
        }
        std::printf("%s: %.2f s, travelled %.1f m, avg %.2f m/s, end (%.1f,%.1f)%s\n", argv[4], t, dist, dist / t, g->player.pos.x, g->player.pos.z, jumped ? " [portal fired]" : "");
    }
}
