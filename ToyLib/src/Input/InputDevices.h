#pragma once
#include "Input/InputSystem.h"
#include <SDL3/SDL.h>

namespace toy::detail {

// ゲームパッドは 1 台だけ所有する。ウィンドウは Application が所有する。
class InputDevices
{
public:
    InputDevices() = default;
    ~InputDevices() { ClosePad(); }
    InputDevices(const InputDevices&) = delete;
    InputDevices& operator=(const InputDevices&) = delete;
    void Initialize(SDL_Window* window, InputState& state);
    void ProcessEvent(const SDL_Event& event, InputState& state);
    void Sample(InputState& state, InputCapture capture);
    void SampleKeyboard(InputState& state, const bool* down, InputCapture capture);
    SDL_Window* Window() const { return mWindow; }

private:
    void OpenPad();
    void ClosePad();
    SDL_Window* mWindow{};
    SDL_MouseButtonFlags mButtons{};
    SDL_Gamepad* mGamepad{};
    std::string mName;
    std::array<bool, static_cast<size_t>(Key::Count)> mBlockedKeys{};
    SDL_MouseButtonFlags mBlockedMouse{};
    SDL_WindowID mWindowId{};
};

} // namespace toy::detail
