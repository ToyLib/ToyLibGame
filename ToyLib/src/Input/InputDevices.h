#pragma once
#include "Input/InputSystem.h"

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
    void Sample(InputState& state, bool editorFocused);

private:
    void OpenPad();
    void ClosePad();
    SDL_Gamepad* mGamepad{};
    SDL_WindowID mWindowId{};
    Uint8 mEditorKeys[SDL_SCANCODE_COUNT]{};
};

} // namespace toy::detail
