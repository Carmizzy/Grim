#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include "../../engine/platform/platform.h"
#include "reaper_scene.h"

#ifndef ASSETS_DIR
#define ASSETS_DIR "assets"
#endif

// The assets: an assets folder beside the game (a packaged copy, e.g. out\Grim
// from tools\package_windows.bat) if there is one, else the source folder's
// (ASSETS_DIR, so edits there show up live in a development build).
static std::string findAssets(const char* exe) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (exe) {
        fs::path beside = fs::absolute(fs::path(exe), ec).parent_path() / "assets";
        if (!ec && fs::exists(beside / "platformer" / "tuning.txt", ec)) return beside.string();
    }
    return ASSETS_DIR;
}

int main(int argc, char** argv) {
    eng::Engine engine;
    engine.push(std::make_unique<ReaperScene>(findAssets(argc > 0 ? argv[0] : nullptr) + "/platformer"));
    eng::WindowConfig config;
    config.title = "Grim";
    return eng::runWindowed(engine, config);
}
