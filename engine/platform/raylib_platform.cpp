// raylib implementation of the platform layer.
#include "platform.h"
#include <cmath>
#include <vector>
#include "raylib.h"

namespace {

const char* kVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec3 fragNormal;
out vec3 fragPos;
out vec4 fragColor;
void main() {
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

// The look (tools/soft_renderer.h does the same for previews):
//  * a sun with soft "wrapped" shading, plus sky light from above;
//  * a cool lavender rim light on edges seen side-on, which lifts dark
//    shapes (Grim's black hoodie) off a dark background, Maximo style;
//  * glowing surfaces (vertex or tint alpha just under 1) are unshaded and
//    flicker gently, each spot at its own rhythm, like flame;
//  * distance fog into the sky colour, for depth.
const char* kFragmentShader = R"(#version 330
in vec3 fragNormal;
in vec3 fragPos;
in vec4 fragColor;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 fogColor;
uniform float time;
out vec4 finalColor;
void main() {
    vec4 base = colDiffuse * fragColor;
    vec3 toEye = viewPos - fragPos;
    float dist = length(toEye);
    float fog = clamp((dist - 20.0) / 55.0, 0.0, 1.0) * 0.55;
    if (fragColor.a < 0.99 || colDiffuse.a < 0.99) {
        float flick = 0.94 + 0.06 * sin(time * 11.0 + fragPos.x * 7.0 + fragPos.y * 5.0)
                           + 0.03 * sin(time * 23.0 + fragPos.z * 9.0);
        vec3 g = colDiffuse.rgb * fragColor.rgb * 1.06 * flick;
        finalColor = vec4(mix(g, fogColor, fog * 0.6), 1.0);
        return;
    }
    vec3 n = normalize(fragNormal);
    vec3 v = toEye / max(dist, 0.0001);
    vec3 sun = normalize(vec3(0.45, 0.85, 0.30));
    float wrapped = max((dot(n, sun) + 0.25) / 1.25, 0.0);
    float sky = 0.5 + 0.5 * n.y;
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0) * clamp(1.0 - abs(n.y), 0.0, 1.0);
    vec3 c = base.rgb * (0.28 + 0.25 * sky + 0.60 * wrapped) + vec3(0.42, 0.36, 0.62) * rim * 0.32;
    finalColor = vec4(mix(c, fogColor, fog), base.a);
}
)";

Color toRay(eng::Color c) { return Color{c.r, c.g, c.b, c.a}; }

Matrix toRay(const eng::Mat4& s) {
    Matrix d;
    d.m0 = s.m[0];  d.m1 = s.m[1];  d.m2 = s.m[2];   d.m3 = s.m[3];
    d.m4 = s.m[4];  d.m5 = s.m[5];  d.m6 = s.m[6];   d.m7 = s.m[7];
    d.m8 = s.m[8];  d.m9 = s.m[9];  d.m10 = s.m[10]; d.m11 = s.m[11];
    d.m12 = s.m[12]; d.m13 = s.m[13]; d.m14 = s.m[14]; d.m15 = s.m[15];
    return d;
}

// Scenes call draw functions in any order; the calls are queued and replayed
// in the order the graphics library needs (3D first, then text on top).
class RaylibRenderer : public eng::Renderer {
public:
    void init() {
        meshes_[0] = GenMeshCube(1.0f, 1.0f, 1.0f);
        meshes_[1] = GenMeshSphere(0.5f, 16, 24);
        meshes_[2] = GenMeshCylinder(0.5f, 1.0f, 24);
        shader_ = LoadShaderFromMemory(kVertexShader, kFragmentShader);
        shader_.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(shader_, "matModel");
        viewPosLoc_ = GetShaderLocation(shader_, "viewPos");
        fogColorLoc_ = GetShaderLocation(shader_, "fogColor");
        timeLoc_ = GetShaderLocation(shader_, "time");
        material_ = LoadMaterialDefault();
        material_.shader = shader_;
    }

    void setClearColor(eng::Color c) override { clear_ = c; }
    void setCamera(const eng::Vec3& p, const eng::Vec3& t, float fov) override {
        camera_.position = Vector3{p.x, p.y, p.z};
        camera_.target = Vector3{t.x, t.y, t.z};
        camera_.up = Vector3{0.0f, 1.0f, 0.0f};
        camera_.fovy = fov;
        camera_.projection = CAMERA_PERSPECTIVE;
    }
    void drawShape(eng::Shape shape, const eng::Mat4& transform, eng::Color color) override {
        shapes_.push_back({static_cast<int>(shape), transform, color});
    }
    int uploadMesh(const eng::MeshData& data) override {
        int n = static_cast<int>(data.vertexCount());
        if (n == 0) return -1;
        Mesh mesh{};
        mesh.vertexCount = n;
        mesh.triangleCount = n / 3;
        mesh.vertices = static_cast<float*>(MemAlloc(sizeof(float) * 3 * n));
        mesh.normals = static_cast<float*>(MemAlloc(sizeof(float) * 3 * n));
        mesh.colors = static_cast<unsigned char*>(MemAlloc(4 * n));
        for (size_t i = 0; i < data.positions.size(); ++i) mesh.vertices[i] = data.positions[i];
        for (size_t i = 0; i < data.normals.size(); ++i) mesh.normals[i] = data.normals[i];
        for (size_t i = 0; i < data.colors.size(); ++i) mesh.colors[i] = data.colors[i];
        UploadMesh(&mesh, false);
        // The graphics card has it now; the copy in memory is not needed
        // (with every level of detail it would come to hundreds of megabytes).
        MemFree(mesh.vertices);
        MemFree(mesh.normals);
        MemFree(mesh.colors);
        mesh.vertices = mesh.normals = nullptr;
        mesh.colors = nullptr;
        for (size_t i = 0; i < loaded_.size(); ++i)
            if (!used_[i]) { loaded_[i] = mesh; used_[i] = true; return static_cast<int>(i); }
        loaded_.push_back(mesh);
        used_.push_back(true);
        return static_cast<int>(loaded_.size() - 1);
    }
    void releaseMesh(int handle) override {
        if (handle < 0 || handle >= static_cast<int>(loaded_.size()) || !used_[handle]) return;
        UnloadMesh(loaded_[handle]);
        used_[handle] = false;
    }
    void drawMesh(int handle, const eng::Mat4& transform, eng::Color tint) override {
        if (handle < 0 || handle >= static_cast<int>(loaded_.size()) || !used_[handle]) return;
        meshCmds_.push_back({handle, transform, tint});
    }
    void drawText(const std::string& text, int x, int y, int size, eng::Color color) override {
        overlay_.push_back({true, text, x, y, size, 0, color});
    }
    void drawRect(int x, int y, int w, int h, eng::Color color) override {
        overlay_.push_back({false, std::string(), x, y, w, h, color});
    }
    bool project(const eng::Vec3& p, float& x, float& y) const override {
        Vector3 v{p.x, p.y, p.z};
        Vector3 f{camera_.target.x - camera_.position.x, camera_.target.y - camera_.position.y,
                  camera_.target.z - camera_.position.z};
        float ahead = (v.x - camera_.position.x) * f.x + (v.y - camera_.position.y) * f.y + (v.z - camera_.position.z) * f.z;
        if (ahead <= 0) return false;
        Vector2 s = GetWorldToScreen(v, camera_);
        x = s.x;
        y = s.y;
        return true;
    }
    int screenWidth() const override { return GetScreenWidth(); }
    int screenHeight() const override { return GetScreenHeight(); }

    void flush() {
        BeginDrawing();
        ClearBackground(toRay(clear_));
        float eye[3] = {camera_.position.x, camera_.position.y, camera_.position.z};
        float fog[3] = {clear_.r / 255.0f, clear_.g / 255.0f, clear_.b / 255.0f};
        float now = static_cast<float>(GetTime());
        SetShaderValue(shader_, viewPosLoc_, eye, SHADER_UNIFORM_VEC3);
        SetShaderValue(shader_, fogColorLoc_, fog, SHADER_UNIFORM_VEC3);
        SetShaderValue(shader_, timeLoc_, &now, SHADER_UNIFORM_FLOAT);
        BeginMode3D(camera_);
        for (const ShapeCmd& s : shapes_) {
            material_.maps[MATERIAL_MAP_DIFFUSE].color = toRay(s.color);
            DrawMesh(meshes_[s.shape], material_, toRay(s.transform));
        }
        for (const MeshCmd& m : meshCmds_) {
            material_.maps[MATERIAL_MAP_DIFFUSE].color = toRay(m.tint);
            DrawMesh(loaded_[m.handle], material_, toRay(m.transform));
        }
        EndMode3D();
        for (const OverlayCmd& o : overlay_) {
            if (o.text) {
                Color shadow{0, 0, 0, static_cast<unsigned char>(160 * o.color.a / 255)};
                DrawText(o.str.c_str(), o.x + 2, o.y + 2, o.a, shadow);
                DrawText(o.str.c_str(), o.x, o.y, o.a, toRay(o.color));
            } else {
                DrawRectangle(o.x, o.y, o.a, o.b, toRay(o.color));
            }
        }
        EndDrawing();
        shapes_.clear();
        meshCmds_.clear();
        overlay_.clear();
    }

private:
    struct ShapeCmd { int shape; eng::Mat4 transform; eng::Color color; };
    // Text and rectangles share one list so they stack in the order drawn.
    struct OverlayCmd { bool text; std::string str; int x, y, a, b; eng::Color color; };
    struct MeshCmd { int handle; eng::Mat4 transform; eng::Color tint; };
    std::vector<Mesh> loaded_;
    std::vector<bool> used_;
    std::vector<MeshCmd> meshCmds_;
    Mesh meshes_[3]{};
    Shader shader_{};
    int viewPosLoc_ = -1, fogColorLoc_ = -1, timeLoc_ = -1;
    Material material_{};
    Camera3D camera_{};
    eng::Color clear_{110, 170, 230, 255};
    std::vector<ShapeCmd> shapes_;
    std::vector<OverlayCmd> overlay_;
};

// Stick with a round deadzone, rescaled so it still reaches full tilt.
void stick(int pad, int axisX, int axisY, float& x, float& y) {
    float sx = GetGamepadAxisMovement(pad, axisX), sy = GetGamepadAxisMovement(pad, axisY);
    float len = std::sqrt(sx * sx + sy * sy);
    const float dead = 0.18f;
    if (len < dead) { x = y = 0; return; }
    float scale = std::fmin(1.0f, (len - dead) / (1.0f - dead)) / len;
    x = sx * scale;
    y = sy * scale;
}

// The first connected controller (Windows may put it in any of the first slots).
int findGamepad() {
    for (int i = 0; i < 4; ++i)
        if (IsGamepadAvailable(i)) return i;
    return -1;
}

// Controller layout (Xbox names; other controllers use the same positions):
//   left stick or D-pad: move     right stick: camera
//   A: jump    X: light attack    Y: heavy attack    B: dodge roll
//   RT: Hara's fireball (hold to keep firing)
//   Start (Menu): restart          Back (View): debug readout
// Keyboard: WASD move, mouse camera, Space jump, J / left click light,
// K / right click heavy, Shift / L dodge, E / middle click fireball,
// R restart, F1 debug, F2 god mode, F3 Hara on or off, Tab frees the mouse.
bool rtWasDown = false;   // the trigger has no "pressed" event of its own on every controller

void readInput(eng::Input& in, float frameDt, bool mouseCaptured) {
    float x = 0, y = 0;
    bool keys = false;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) x += 1;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) x -= 1;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) y += 1;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) y -= 1;
    keys = x != 0 || y != 0;

    in.lookX = in.lookY = 0;
    if (mouseCaptured) {
        Vector2 mouse = GetMouseDelta();
        in.lookX += mouse.x * 0.0030f;
        in.lookY += mouse.y * 0.0030f;
        if (std::fabs(mouse.x) + std::fabs(mouse.y) > 2.0f) keys = true;
    }
    bool jumpDown = IsKeyDown(KEY_SPACE);
    if (IsKeyPressed(KEY_SPACE)) { in.jumpPressed = true; keys = true; }
    if (IsKeyPressed(KEY_J) || (mouseCaptured && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) { in.attackPressed = true; keys = true; }
    if (IsKeyPressed(KEY_K) || (mouseCaptured && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) { in.heavyPressed = true; keys = true; }
    if (IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_L)) { in.dodgePressed = true; keys = true; }
    if (IsKeyPressed(KEY_R)) in.restartPressed = true;
    if (IsKeyPressed(KEY_F)) { in.interactPressed = true; keys = true; }
    if (IsKeyPressed(KEY_F1)) in.debugPressed = true;
    if (IsKeyPressed(KEY_F2)) in.godPressed = true;
    if (IsKeyPressed(KEY_F3)) in.sidekickPressed = true;
    bool fireDown = IsKeyDown(KEY_E) || (mouseCaptured && IsMouseButtonDown(MOUSE_BUTTON_MIDDLE));
    if (IsKeyPressed(KEY_E) || (mouseCaptured && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE))) { in.firePressed = true; keys = true; }

    int pad = findGamepad();
    bool padUsed = false;
    if (pad >= 0) {
        float lx, ly, rx, ry;
        stick(pad, GAMEPAD_AXIS_LEFT_X, GAMEPAD_AXIS_LEFT_Y, lx, ly);
        stick(pad, GAMEPAD_AXIS_RIGHT_X, GAMEPAD_AXIS_RIGHT_Y, rx, ry);
        x += lx;
        y -= ly;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) x += 1;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) x -= 1;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_UP)) y += 1;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) y -= 1;
        // Camera: faster near full tilt, gentle for small corrections.
        in.lookX += rx * std::fabs(rx) * 3.2f * frameDt;
        in.lookY += ry * std::fabs(ry) * 2.0f * frameDt;
        padUsed = lx != 0 || ly != 0 || rx != 0 || ry != 0;
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) in.jumpPressed = true;
        if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) jumpDown = true;
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) in.attackPressed = true;   // X
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_UP)) in.heavyPressed = true;     // Y
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) in.dodgePressed = true;  // B
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) in.interactPressed = true; // LB
        // RT: read as an axis (rest -1, fully pulled +1) as well as a button,
        // since controllers report triggers differently.
        bool rt = IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2) ||
                  GetGamepadAxisMovement(pad, GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.2f;
        if (rt && !rtWasDown) { in.firePressed = true; padUsed = true; }
        rtWasDown = rt;
        if (rt) fireDown = true;
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT)) in.restartPressed = true;
        if (IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_LEFT)) in.debugPressed = true;
        int b = GetGamepadButtonPressed();
        if (b != GAMEPAD_BUTTON_UNKNOWN) padUsed = true;
    }
    // On-screen hints follow whichever was used last.
    if (padUsed) in.usingGamepad = true;
    else if (keys) in.usingGamepad = false;
    in.moveX = x < -1 ? -1 : (x > 1 ? 1 : x);
    in.moveY = y < -1 ? -1 : (y > 1 ? 1 : y);
    in.jumpHeld = jumpDown;
    in.fireHeld = fireDown;
}

} // namespace

namespace eng {

int runWindowed(Engine& engine, const WindowConfig& config) {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(config.width, config.height, config.title.c_str());
    if (!IsWindowReady()) return 1;

    RaylibRenderer renderer;
    renderer.init();
    DisableCursor(); // capture the mouse for camera look
    bool mouseCaptured = true;

    Input input;
    // Even frame timing: the measured frame time wobbles a little from frame
    // to frame, and motion wobbles with it. While it stays within a little of
    // the monitor's refresh interval, use exactly that interval instead.
    int refresh = GetMonitorRefreshRate(GetCurrentMonitor());
    while (!WindowShouldClose() && !engine.wantsQuit()) {
        // Tab releases or recaptures the mouse.
        if (IsKeyPressed(KEY_TAB)) {
            mouseCaptured = !mouseCaptured;
            if (mouseCaptured) DisableCursor(); else EnableCursor();
        }
        float dt = GetFrameTime();
        if (refresh > 0) {
            float tick = 1.0f / static_cast<float>(refresh);
            if (std::fabs(dt - tick) < tick * 0.2f) dt = tick;
        }
        readInput(input, dt, mouseCaptured);
        engine.frame(dt, input);
        engine.draw(renderer);
        renderer.flush();
    }
    CloseWindow();
    return 0;
}

} // namespace eng
