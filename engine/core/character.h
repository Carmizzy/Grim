// A 3D platformer character controller: run, jump, double jump.
#pragma once
#include "collision.h"
#include "datafile.h"
#include "math.h"

namespace eng {

// Every number that shapes how the character feels. Loaded from a text file.
struct CharacterTuning {
    float runSpeed = 9.0f;         // top speed, metres per second
    float accel = 60.0f;           // speeding up on the ground
    float decel = 50.0f;           // slowing down on the ground
    float airAccel = 30.0f;        // steering in the air
    float airDecel = 8.0f;         // slowing down in the air with no input
    float gravity = 38.0f;
    float maxFallSpeed = 40.0f;
    float jumpSpeed = 15.0f;       // upward speed of a jump
    float doubleJumpSpeed = 13.0f;
    float jumpCut = 0.45f;         // upward speed kept when jump is released early
    int airJumps = 1;              // jumps allowed in the air (1 = double jump)
    float coyoteTime = 0.10f;      // grace period to jump after leaving a ledge
    float jumpBuffer = 0.12f;      // a press this soon before landing still jumps
    float turnSpeed = 14.0f;       // how quickly the character turns to face movement

    void load(const DataFile& file);
};

struct CharacterInput {
    float moveX = 0; // desired direction in world space, length 0..1
    float moveZ = 0;
    bool jumpPressed = false;
    bool jumpHeld = false;
    // Overrides for moves like a dodge roll: top speed and acceleration to use
    // instead of the tuning values (negative = use the tuning).
    float speed = -1;
    float accel = -1;
    // Set when he starts the step standing on a moving platform. rideDelta is
    // how far that platform moved this step; rideVel is its speed. He is
    // carried by the delta. A jump keeps the sideways speed and any upward
    // speed, so leaving the platform carries that momentum. rideIndex is the
    // platform to ignore while being carried (it must not block him).
    bool riding = false;
    int rideIndex = -1;
    Vec3 rideDelta;
    Vec3 rideVel;
};

class Character {
public:
    Vec3 pos;                       // centre of the collision box
    Vec3 vel;
    Vec3 half{0.4f, 0.9f, 0.4f};    // collision box half-size (0.8 wide, 1.8 tall)
    float facing = 0;               // radians; 0 faces +z
    bool grounded = false;

    // True only on the step the event happened.
    bool justJumped = false;
    bool justDoubleJumped = false;
    bool justLanded = false;

    void teleport(const Vec3& p);
    void update(float dt, const CharacterInput& in, const CollisionWorld& world,
                const CharacterTuning& tuning);

private:
    int airJumpsLeft_ = 0;
    float coyote_ = 0;
    float buffer_ = 0;
    bool canCut_ = false;
};

} // namespace eng
