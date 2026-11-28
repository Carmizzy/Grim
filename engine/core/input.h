// Device-independent input. The platform layer fills this in; games only read it.
#pragma once

namespace eng {

struct Input {
    // Held state, refreshed every frame.
    float moveX = 0;   // -1 left .. +1 right
    float moveY = 0;   // -1 back .. +1 forward
    bool jumpHeld = false;
    bool fireHeld = false;    // sidekick's ranged attack held down

    // Per-frame camera look, in radians. Positive lookX = look right, positive lookY = look down.
    float lookX = 0;
    float lookY = 0;

    // "Pressed this moment" flags. The platform sets them; the engine clears them
    // after a simulation step has seen them, so a press is never lost or seen twice.
    bool jumpPressed = false;
    bool attackPressed = false;   // light attack
    bool heavyPressed = false;    // heavy attack
    bool dodgePressed = false;    // dodge roll
    bool firePressed = false;     // sidekick's ranged attack (Hara's fireball)
    bool restartPressed = false;
    bool debugPressed = false;
    bool godPressed = false;      // test builds: toggle not taking damage
    bool sidekickPressed = false; // test builds: toggle the sidekick on and off
    bool interactPressed = false; // use what Grim is next to (the horde altar)

    // True when the controller was used more recently than the keyboard and mouse.
    bool usingGamepad = false;
};

} // namespace eng
