#pragma once
#include "Utils/MathUtil.h"

namespace toy::detail {

inline float FilterTrigger(int input)
{
    const int   deadZone = 250;
    const float maxValue = 32767.0f;

    float retVal = 0.0f;
    int absValue = input > 0 ? input : -input;

    if (absValue > deadZone)
    {
        retVal = static_cast<float>(absValue - deadZone) /
                 (maxValue - deadZone);
        retVal = input > 0 ? retVal : -retVal;
        retVal = Math::Clamp(retVal, -1.0f, 1.0f);
    }
    return retVal;
}

//=============================================================
// アナログ入力フィルタ（2D ベクトル）
//   - 円形デッドゾーン & 正規化
//=============================================================
inline Vector2 FilterStick(int inputX, int inputY)
{
    const float deadZone = 8000.0f;
    const float maxValue = 30000.0f;

    Vector2 dir(static_cast<float>(inputX),
                static_cast<float>(inputY));
    float length = dir.Length();

    if (length < deadZone)
    {
        dir = Vector2::Zero;
    }
    else
    {
        float f = (length - deadZone) / (maxValue - deadZone);
        f = Math::Clamp(f, 0.0f, 1.0f);
        dir *= f / length;
    }
    return dir;
}

} // namespace toy::detail
