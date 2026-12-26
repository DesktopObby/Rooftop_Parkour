#pragma once

#include <cstddef>
#include <numbers>

enum class Trick { none, front, back, left, right, cork, gainer, webster, spin };

struct TrickStyle {
    const char* name;
    float duration, pitch, roll, twist, tuck, forwardTravel, lead;
};

inline constexpr float fullTurn = 2.0f * std::numbers::pi_v<float>;

inline constexpr TrickStyle tricks[] = {
    {"",            0,     0,   0,   0, 0,    0,    0},
    {"프론트 플립", 0.61f, -1,   0,   0, 0.88f, 0,    0},
    {"백 플립",     0.63f,  1,   0,   0, 0.90f, 0,    0},
    {"왼쪽 사이드 플립", 0.60f, 0, 1, 0, 0.82f, 0, -0.5f},
    {"오른쪽 사이드 플립", 0.60f, 0, -1, 0, 0.82f, 0, 0.5f},
    {"코르크",      0.68f, 0.55f, -0.83f, 1, 0.68f, 0.8f, 1},
    {"게이너",      0.67f, 1,    0,   0, 0.67f,  2.4f, 1},
    {"웹스터",      0.58f, -1,   0,   0, 0.70f, 2.0f, -1},
    {"360 스핀",    0.49f, 0,    0,   1, 0.26f,  0,    0}
};

inline constexpr const TrickStyle& style(Trick trick) {
    return tricks[static_cast<std::size_t>(trick)];
}
