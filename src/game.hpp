#pragma once

#include "tricks.hpp"

#include <algorithm>
#include <cmath>

struct Vec3 {
    float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline Vec3 unit(Vec3 v) { return v * (1.0f / std::sqrt(dot(v, v))); }

inline constexpr float roofHalfWidth = 8.0f;
inline constexpr float roofHalfDepth = 7.0f;
inline constexpr float tickSeconds = 1.0f / 120.0f;

struct Input {
    bool forward = false;
    bool backward = false;
    bool left = false;
    bool right = false;
    bool jump = false;
    bool modified = false;
};

struct Game {
    Vec3 position{0, 0, 2.6f};
    float verticalSpeed = 0;
    float facing = 0;
    float stride = 0;
    bool walking = false;
    bool grounded = true;
    Trick queued = Trick::none;
    Trick active = Trick::none;
    Trick landed = Trick::none;
    float trickTime = 0;
    float trickDuration = 0;

    void select(Trick trick) {
        if (grounded) {
            queued = trick;
            return;
        }
        if (active != Trick::none || position.y < 0) {
            return;
        }

        const float remaining = (verticalSpeed + std::sqrt(verticalSpeed * verticalSpeed +
                                                          42.0f * position.y)) / 21.0f;
        if (remaining >= 0.36f) {
            start(trick, std::min(style(trick).duration, remaining - 0.035f));
        }
    }

    float trickProgress() const {
        return active == Trick::none ? 0.0f : std::min(1.0f, trickTime / trickDuration);
    }

    void step(Input& input, float cameraYaw) {
        const float forwardAxis = static_cast<float>(input.forward) - static_cast<float>(input.backward);
        const float rightAxis = static_cast<float>(input.right) - static_cast<float>(input.left);
        const Vec3 ahead{std::sin(cameraYaw), 0, -std::cos(cameraYaw)};
        const Vec3 right{std::cos(cameraYaw), 0, std::sin(cameraYaw)};
        const Vec3 movement = ahead * forwardAxis + right * rightAxis;
        walking = !input.modified && dot(movement, movement) > 0;
        if (walking) {
            position = position + unit(movement) * (5.8f * tickSeconds);
            if (active == Trick::none) {
                facing = std::atan2(movement.x, -movement.z);
            }
            stride = std::remainder(stride + 13.0f * tickSeconds, fullTurn);
        } else {
            stride = 0;
        }

        if (input.jump && grounded) {
            verticalSpeed = 7.8f;
            grounded = false;
            landed = Trick::none;
            if (queued != Trick::none) {
                start(queued, style(queued).duration);
                queued = Trick::none;
            }
        }
        input.jump = false;

        if (active != Trick::none && trickProgress() < 1.0f) {
            const Vec3 forward{std::sin(facing), 0, -std::cos(facing)};
            position = position + forward * (style(active).forwardTravel * tickSeconds);
            trickTime += tickSeconds;
        }

        const bool aboveRoof = std::abs(position.x) <= roofHalfWidth &&
                               std::abs(position.z) <= roofHalfDepth;
        if (!aboveRoof) {
            grounded = false;
        }
        if (!grounded) {
            const float previousHeight = position.y;
            verticalSpeed -= 21.0f * tickSeconds;
            position.y += verticalSpeed * tickSeconds;
            if (aboveRoof && previousHeight >= 0 && position.y <= 0 && verticalSpeed <= 0) {
                position.y = 0;
                verticalSpeed = 0;
                grounded = true;
                landed = trickProgress() >= 1.0f ? active : Trick::none;
                active = Trick::none;
            }
        }
        if (position.y < -24) {
            *this = Game{};
        }
    }

private:
    void start(Trick trick, float duration) {
        active = trick;
        trickTime = 0;
        trickDuration = duration;
    }
};

struct Camera {
    float yaw = 0;
    float pitch = -0.32f;
    float distance = 6.3f;

    void turn(float mouseX, float mouseY) {
        yaw = std::remainder(yaw + mouseX * 0.004f, 6.2831853f);
        pitch = std::clamp(pitch - mouseY * 0.004f, -1.22f, 0.27f);
    }

    void zoom(float wheel) { distance = std::clamp(distance - wheel * 0.55f, 3.0f, 10.0f); }

    Vec3 target(const Game& game) const { return game.position + Vec3{0, 1.05f, 0}; }

    Vec3 eye(const Game& game) const {
        const float horizontal = std::cos(pitch) * distance;
        const Vec3 aim = target(game);
        Vec3 eye = aim + Vec3{-std::sin(yaw) * horizontal, -std::sin(pitch) * distance,
                              std::cos(yaw) * horizontal};
        if (game.position.y >= 0) {
            eye.y = std::max(0.26f, eye.y);
        }
        return eye;
    }
};
