#pragma once

#include "Utils/MathUtil.h"

namespace toy {

struct OceanShoreSettings
{
    bool depthColor { false };
    float depthRange { 4.f };
    bool foamEnabled { false };
    float foamWidth { .5f }; // 海岸からの水平距離ではなく、水深の範囲
    float foamStrength { .85f };
    float foamSpeed { .8f };
    Vector3 foamColor { .9f, .98f, 1.f };
};

} // namespace toy
