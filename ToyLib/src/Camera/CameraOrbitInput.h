#pragma once
#include "Input/InputSystem.h"
#include "Utils/MathUtil.h"

namespace toy {
struct CameraOrbitInput
{
    float yawSpeed;
    float height;

    static CameraOrbitInput Read(const InputState& state)
    {
        // キーとスティックの同方向入力は重ねず、逆方向同士は打ち消す。
        constexpr float threshold = .3f;
        const auto stick = state.Gamepad.RightStick();
        const bool right = state.Down(Button::Right) || stick.x > threshold;
        const bool left = state.Down(Button::Left) || stick.x < -threshold;
        const bool raise = state.Down(Button::Down) || stick.y < -threshold;
        const bool lower = state.Down(Button::Up) || stick.y > threshold;
        return {(right - left) * Math::ToRadians(120.f), float(raise - lower)};
    }
};
} // namespace toy
