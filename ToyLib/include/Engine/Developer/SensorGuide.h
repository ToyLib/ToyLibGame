#pragma once

#include "Utils/MathUtil.h"
#include <algorithm>
#include <cmath>

namespace toy {

// QueryView の距離・内積判定をローカル +Z 前方の水平／垂直断面で示す。
template<class Line>
void DrawSensorGuide(float fovRad, float sight, float nearDistance, bool top, Line line)
{
    if (sight <= 0)
    {
        return;
    }
    const float half = fovRad * .5f;
    // 近距離の判定範囲が視界の最大距離を超えないよう、ガイドの半径を制限する。
    const float radius = std::clamp(nearDistance, 0.f, sight);
    auto point = [](float angle, float distance, bool vertical)
    {
        const float t = std::sin(angle) * distance;
        return Vector3(vertical ? 0 : t, vertical ? t : 0, std::cos(angle) * distance);
    };
    for (bool vertical : {false, true})
    {
        if (top && vertical)
        {
            continue;
        }
        if (radius < sight)
        {
            for (float edge : {-half, half})
            {
                line(point(edge, radius, vertical), point(edge, sight, vertical), false);
            }
        }
        for (int i = 0; i < 64; ++i)
        {
            const float a = i / 32.f - 1.f;
            const float b = (i + 1) / 32.f - 1.f;
            if (radius < sight)
            {
                line(point(a * half, sight, vertical), point(b * half, sight, vertical), false);
            }
            if (radius > 0)
            {
                line(point(a * Math::Pi, radius, vertical), point(b * Math::Pi, radius, vertical), true);
            }
        }
    }
    line(Vector3::Zero, Vector3(0, 0, sight), false);
}

} // namespace toy
