#include "character.h"
#include <algorithm>
#include <cmath>

namespace eng {

void CharacterTuning::load(const DataFile& file) {
    for (const DataLine& l : file.lines) {
        const std::string& k = l.key();
        float v = l.num(1);
        if (k == "run_speed") runSpeed = v;
        else if (k == "accel") accel = v;
        else if (k == "decel") decel = v;
        else if (k == "air_accel") airAccel = v;
        else if (k == "air_decel") airDecel = v;
        else if (k == "gravity") gravity = v;
        else if (k == "max_fall_speed") maxFallSpeed = v;
        else if (k == "jump_speed") jumpSpeed = v;
        else if (k == "double_jump_speed") doubleJumpSpeed = v;
        else if (k == "jump_cut") jumpCut = v;
        else if (k == "air_jumps") airJumps = static_cast<int>(v);
        else if (k == "coyote_time") coyoteTime = v;
        else if (k == "jump_buffer") jumpBuffer = v;
        else if (k == "turn_speed") turnSpeed = v;
    }
}

void Character::teleport(const Vec3& p) {
    pos = p;
    vel = Vec3();
    grounded = false;
    airJumpsLeft_ = 0;
    coyote_ = buffer_ = 0;
    canCut_ = false;
}

void Character::update(float dt, const CharacterInput& in, const CollisionWorld& world,
                       const CharacterTuning& t) {
    justJumped = justDoubleJumped = justLanded = false;
    bool standing = grounded;   // before a jump clears it; a platform carry uses this

    // --- Horizontal movement: steer the current velocity toward the wanted one.
    Vec3 wish(in.moveX, 0, in.moveZ);
    float wishLen = length(wish);
    if (wishLen > 1.0f) { wish = wish * (1.0f / wishLen); wishLen = 1.0f; }
    bool moving = wishLen > 0.01f;

    Vec3 target = wish * (in.speed >= 0 ? in.speed : t.runSpeed);
    float rate = moving ? (grounded ? t.accel : t.airAccel) : (grounded ? t.decel : t.airDecel);
    if (in.accel >= 0) rate = in.accel;
    Vec3 horizontal(vel.x, 0, vel.z);
    Vec3 diff = target - horizontal;
    float diffLen = length(diff);
    float maxChange = rate * dt;
    horizontal = diffLen <= maxChange ? target : horizontal + diff * (maxChange / diffLen);
    vel.x = horizontal.x;
    vel.z = horizontal.z;

    if (moving) {
        float want = std::atan2(wish.x, wish.z);
        facing = wrapAngle(facing + wrapAngle(want - facing) * std::min(1.0f, t.turnSpeed * dt));
    }

    // --- Jumping.
    coyote_ = grounded ? t.coyoteTime : std::max(0.0f, coyote_ - dt);
    buffer_ = in.jumpPressed ? t.jumpBuffer : std::max(0.0f, buffer_ - dt);

    if (buffer_ > 0) {
        if (coyote_ > 0) {
            vel.y = t.jumpSpeed;
            grounded = false;
            coyote_ = buffer_ = 0;
            canCut_ = true;
            justJumped = true;
        } else if (airJumpsLeft_ > 0) {
            vel.y = t.doubleJumpSpeed;
            --airJumpsLeft_;
            buffer_ = 0;
            canCut_ = true;
            justDoubleJumped = true;
        }
    }
    // Letting go of jump early cuts the rise short, giving variable jump height.
    if (canCut_ && !in.jumpHeld && vel.y > 0) {
        vel.y *= t.jumpCut;
        canCut_ = false;
    }

    // Standing on a moving platform. Done before gravity so he leaves from
    // where the platform is now. A jump is not a carry: he keeps the
    // platform's sideways speed, and its upward speed, and rises off it.
    // Downward speed is not added, so jumping off a falling platform still
    // goes up. Bobby's call.
    if (in.riding && (justJumped || justDoubleJumped)) {
        vel.x += in.rideVel.x;
        vel.z += in.rideVel.z;
        if (in.rideVel.y > 0) vel.y += in.rideVel.y;
    } else if (in.riding && standing) {
        world.moveBox(pos, half, in.rideDelta, in.rideIndex);
    }

    // --- Gravity and collision.
    vel.y = std::max(vel.y - t.gravity * dt, -t.maxFallSpeed);
    bool wasGrounded = grounded;
    MoveResult hit = world.moveBox(pos, half, vel * dt);
    if (hit.hitGround) {
        vel.y = 0;
        grounded = true;
        airJumpsLeft_ = t.airJumps;
        canCut_ = false;
        if (!wasGrounded) justLanded = true;
    } else {
        // Walking off a ledge still leaves the air jumps available.
        if (wasGrounded && !justJumped) airJumpsLeft_ = t.airJumps;
        grounded = false;
    }
    if (hit.hitCeiling && vel.y > 0) vel.y = 0;
    // A platform that moved into him (he was not standing on it, or a wall
    // stopped the carry short of its full move) pushes him out. The push
    // stops at other solid things, so he is not shoved through a wall.
    world.pushOutOfPlatforms(pos, half);
}

} // namespace eng
