#include "engine.h"

namespace eng {

void Engine::push(std::unique_ptr<Scene> scene) { pendingPush_.push_back(std::move(scene)); }
void Engine::pop() { ++pendingPops_; }

// Scene changes are applied between steps so a scene is never destroyed while
// its own code is still running.
void Engine::applyPending() {
    while (pendingPops_ > 0 && !stack_.empty()) {
        stack_.pop_back();
        --pendingPops_;
    }
    pendingPops_ = 0;
    for (auto& s : pendingPush_) {
        stack_.push_back(std::move(s));
        stack_.back()->onEnter(*this);
    }
    pendingPush_.clear();
}

int Engine::frame(float frameDt, Input& input) {
    applyPending();
    if (frameDt > 0.25f) frameDt = 0.25f; // avoid a huge catch-up after a stall
    if (Scene* s = top()) s->frameUpdate(*this, frameDt, input);

    accumulator_ += frameDt;
    int steps = 0;
    while (accumulator_ >= fixedDt) {
        applyPending();
        if (Scene* s = top()) s->fixedUpdate(*this, fixedDt, input);
        // The step has seen the presses; clear them so they fire exactly once.
        input.jumpPressed = false;
        input.attackPressed = false;
        input.heavyPressed = false;
        input.dodgePressed = false;
        input.firePressed = false;
        input.sidekickPressed = false;
        input.interactPressed = false;
        input.restartPressed = false;
        input.debugPressed = false;
        input.godPressed = false;
        accumulator_ -= fixedDt;
        time_ += fixedDt;
        ++steps;
    }
    return steps;
}

void Engine::draw(Renderer& renderer) {
    if (Scene* s = top()) s->draw(*this, renderer, accumulator_ / fixedDt);
}

} // namespace eng
