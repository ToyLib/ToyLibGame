#pragma once

#include "ToyGen/Gradient.h"
#include "Utils/MathUtil.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ouroboros {

inline constexpr float Pi = std::numbers::pi_v<float>;
inline constexpr float TwoPi = 2.0f * Pi;
inline constexpr float RingRadius = 4.0f;

using toygen::SmoothStep;

// The ring every scene shares. A slightly tilted, wavy circle so the head can pass over its tail.
inline Vector3 CenterAt(float angle, float radiusScale = 1.0f)
{
    const float wave = 0.35f * std::sin(2.0f * angle) + 0.15f * std::sin(angle);
    return Vector3{RingRadius * radiusScale * std::cos(angle), wave,
                   RingRadius * radiusScale * std::sin(angle)};
}

// The snake's colors: 0 at the tail, 1 at the head.
inline const toygen::Gradient& SnakeGradient()
{
    static const toygen::Gradient gradient{{0.0f, Vector3{0.20f, 0.18f, 0.80f}},
                                           {0.6f, Vector3{0.95f, 0.15f, 0.22f}},
                                           {1.0f, Vector3{1.0f, 0.92f, 0.85f}}};
    return gradient;
}

inline Vector3 Tint(float s) { return SnakeGradient().At(s); }

} // namespace ouroboros
