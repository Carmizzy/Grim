// Third-person camera that orbits a target point.
#pragma once
#include <cmath>
#include "math.h"

namespace eng {

struct OrbitCamera {
    float yaw = 0;          // radians; 0 puts the camera on the +z side looking toward -z
    float pitch = 0.35f;    // radians above the horizon
    float distance = 9.0f;
    float minPitch = -0.15f;
    float maxPitch = 1.35f;
    float fov = 55.0f;
    Vec3 target;

    void look(float dx, float dy) {
        yaw = wrapAngle(yaw - dx);
        pitch = clampf(pitch + dy, minPitch, maxPitch);
    }
    Vec3 position() const {
        float c = std::cos(pitch);
        return target + Vec3(c * std::sin(yaw), std::sin(pitch), c * std::cos(yaw)) * distance;
    }
    // Ground-plane directions for camera-relative movement.
    Vec3 forward() const { return {-std::sin(yaw), 0, -std::cos(yaw)}; }
    Vec3 right() const { return {std::cos(yaw), 0, -std::sin(yaw)}; }
};

} // namespace eng
