#pragma once

#include "game.hpp"

#include <array>

struct Basis {
    Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};

    Vec3 apply(Vec3 v) const { return x * v.x + y * v.y + z * v.z; }

    Basis then(const Basis& next) const {
        return {apply(next.x), apply(next.y), apply(next.z)};
    }
};

inline Basis axisRotation(Vec3 axis, float angle) {
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    const auto rotate = [&](Vec3 v) {
        return v * cosine + cross(axis, v) * sine + axis * (dot(axis, v) * (1.0f - cosine));
    };
    return {rotate({1, 0, 0}), rotate({0, 1, 0}), rotate({0, 0, 1})};
}

inline Basis pitchRotation(float angle) { return axisRotation({1, 0, 0}, angle); }
inline Basis yawRotation(float angle) { return axisRotation({0, 1, 0}, angle); }

struct AvatarPart {
    Vec3 center, extent, color;
    Basis orientation;
};

inline std::array<AvatarPart, 15> avatarPose(const Game& game) {
    constexpr Vec3 jacket{0.105f, 0.117f, 0.131f};
    constexpr Vec3 fabric{0.071f, 0.083f, 0.096f};
    constexpr Vec3 joints{0.048f, 0.055f, 0.068f};
    constexpr Vec3 helmet{0.126f, 0.137f, 0.155f};
    constexpr float pivotHeight = 0.91f;

    const auto& trick = style(game.active);
    const float phase = game.trickProgress();
    const float eased = phase * phase * (3.0f - 2.0f * phase);
    const float turn = eased * fullTurn;
    const float tuck = trick.tuck * std::sin(phase * (fullTurn * 0.5f));
    const float stance = game.walking && game.grounded ? std::sin(game.stride) * 0.54f : 0;
    const float lean = game.walking && game.grounded ? -0.12f : 0;
    Basis root = yawRotation(-game.facing).then(pitchRotation(lean));
    if (trick.pitch != 0 || trick.roll != 0) {
        root = root.then(axisRotation(unit({trick.pitch, 0, trick.roll}), turn));
    }
    root = root.then(yawRotation(turn * trick.twist));

    std::array<AvatarPart, 15> parts{};
    std::size_t next = 0;
    const Vec3 pivot = game.position + Vec3{0, pivotHeight, 0};
    const auto add = [&](Vec3 local, Vec3 extent, Vec3 color, Basis orientation = {}) {
        parts[next++] = {pivot + root.apply(local), extent, color, root.then(orientation)};
    };

    add({0, 0.83f, -0.025f}, {0.30f, 0.32f, 0.30f}, helmet, pitchRotation(tuck * 0.24f));
    add({0, 0.45f, 0}, {0.48f, 0.41f, 0.30f}, jacket);
    add({0, 0.14f, 0.015f}, {0.38f, 0.23f, 0.28f}, fabric);

    for (float side : {-1.0f, 1.0f}) {
        const float lead = side * trick.lead * tuck;
        const Basis upperArm = axisRotation({0, 0, 1}, side * (0.14f + tuck * 0.28f))
            .then(pitchRotation(-side * stance + tuck * (0.66f + 0.44f * lead)));
        const Vec3 shoulder{side * 0.31f, 0.59f, 0};
        const Vec3 elbow = shoulder + upperArm.apply({0, -0.29f, 0});
        const Basis forearm = upperArm.then(pitchRotation(0.11f + 0.75f * tuck));
        const Vec3 wrist = elbow + forearm.apply({0, -0.24f, 0});
        add(shoulder + upperArm.apply({0, -0.145f, 0}), {0.155f, 0.28f, 0.165f}, jacket, upperArm);
        add(elbow + forearm.apply({0, -0.12f, 0}), {0.136f, 0.23f, 0.148f}, fabric, forearm);
        add(wrist + forearm.apply({0, -0.064f, 0}), {0.122f, 0.12f, 0.126f}, joints, forearm);

        const float air = game.grounded ? 0.0f : 0.12f;
        const Basis thigh = pitchRotation(side * stance + air + tuck * (1.29f + lead * 0.57f));
        const Vec3 hip{side * 0.105f, 0.055f, 0};
        const Vec3 knee = hip + thigh.apply({0, -0.40f, 0});
        const Basis shin = thigh.then(pitchRotation(-0.045f - air - tuck * 1.40f));
        const Vec3 ankle = knee + shin.apply({0, -0.39f, 0});
        add(hip + thigh.apply({0, -0.20f, 0}), {0.185f, 0.39f, 0.205f}, fabric, thigh);
        add(knee + shin.apply({0, -0.195f, 0}), {0.155f, 0.38f, 0.164f}, jacket, shin);
        add(ankle + shin.apply({0, -0.09f, -0.06f}), {0.166f, 0.145f, 0.275f}, joints, shin);
    }
    return parts;
}
