// The engine loop and scene stack.
//
// A Scene is one self-contained game or screen. Scenes stack: pushing a scene
// pauses the one beneath it and popping returns to it. That is the hook for
// running one game inside another (minigames).
#pragma once
#include <memory>
#include <vector>
#include "input.h"
#include "renderer.h"

namespace eng {

class Engine;

class Scene {
public:
    virtual ~Scene() = default;
    virtual void onEnter(Engine&) {}
    // Once per rendered frame, before any simulation steps. Use for camera look.
    virtual void frameUpdate(Engine&, float /*frameDt*/, const Input&) {}
    // Fixed-rate simulation step. All gameplay goes here so it behaves the same
    // at any frame rate.
    virtual void fixedUpdate(Engine&, float dt, const Input&) = 0;
    // alpha is 0..1: how far the frame is between the last two simulation steps.
    virtual void draw(Engine&, Renderer&, float alpha) = 0;
};

class Engine {
public:
    float fixedDt = 1.0f / 120.0f;

    void push(std::unique_ptr<Scene> scene);
    void pop();
    void requestQuit() { quit_ = true; }
    bool wantsQuit() const { return quit_; }
    Scene* top() { return stack_.empty() ? nullptr : stack_.back().get(); }
    size_t sceneCount() const { return stack_.size(); }
    double time() const { return time_; }

    // Advance by one rendered frame. Runs zero or more fixed steps. Returns the
    // number of steps run.
    int frame(float frameDt, Input& input);
    void draw(Renderer& renderer);

private:
    void applyPending();
    std::vector<std::unique_ptr<Scene>> stack_;
    std::vector<std::unique_ptr<Scene>> pendingPush_;
    int pendingPops_ = 0;
    float accumulator_ = 0;
    double time_ = 0;
    bool quit_ = false;
};

} // namespace eng
