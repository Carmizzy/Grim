// The platform layer: opens a window, reads devices, and draws. This is the
// only part of the engine that knows which graphics library is in use.
#pragma once
#include <string>
#include "../core/engine.h"

namespace eng {

struct WindowConfig {
    int width = 1280;
    int height = 720;
    std::string title = "Game";
};

// Opens the window and runs the engine until the player quits.
int runWindowed(Engine& engine, const WindowConfig& config);

} // namespace eng
