#pragma once
#include "Input/InputSystem.h"
#include <vector>

namespace toy::detail {

struct ButtonBinding
{
    std::string label; // 設定で最初に有効なキーとパッドの表示名
    std::vector<SDL_Scancode>      Keyboard; // キーボード
    std::vector<SDL_GamepadButton> Gamepad;  // パッドボタン (SDL3 Gamepad)
};

class InputBindings
{
public:
    bool Load(const std::string& defaultPath, const std::string& userPath);
    bool Down(const InputState& state, GameButton button) const;
    const std::string& Label(GameButton button) const
    {
        return mButtonBindings.at(static_cast<size_t>(button)).label;
    }

private:
    std::array<ButtonBinding, static_cast<size_t>(GameButton::Count)> mButtonBindings;
};

} // namespace toy::detail
