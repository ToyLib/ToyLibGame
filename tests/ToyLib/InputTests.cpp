#include "TestSupport.h"
#include "Input/InputSystem.h"
#include <SDL3/SDL.h>
#include <filesystem>
#include <fstream>

namespace tests {

void RunInputTests()
{
    using namespace toy;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    auto* window = SDL_CreateWindow("Input", 64, 64, SDL_WINDOW_HIDDEN);
    CHECK(window);
    SDL_VirtualJoystickDesc desc{};
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    auto* pad = SDL_OpenJoystick(id);
    CHECK(pad);
    InputSystem system;
    CHECK(system.Initialize(window));
    const auto& state = system.GetState();
    const std::string config = "test-input-bindings.json";
    std::ofstream(config) << R"({"buttons":{"A":{"gamepad":["A","B"]}}})";
    CHECK(system.LoadButtonConfig(config, "test-input-override.json"));
    std::filesystem::remove(config);
    std::filesystem::remove("test-input-override.json");

    system.PrepareForUpdate();
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = SDL_GetWindowID(window);
    event.button.button = SDL_BUTTON_LEFT;
    system.ProcessEvent(event);
    system.Update();
    CHECK(state.Mouse.GetButtonState(SDL_BUTTON_LEFT) == EPressed);
    system.PrepareForUpdate();
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.windowID++;
    system.ProcessEvent(event);
    system.Update();
    CHECK(state.Mouse.GetButtonState(SDL_BUTTON_LEFT) == EHeld);
    system.PrepareForUpdate();
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    event.window.windowID = SDL_GetWindowID(window);
    system.ProcessEvent(event);
    system.Update();
    CHECK(state.Mouse.GetButtonState(SDL_BUTTON_LEFT) == EReleased);

    const auto frame = [&](int index, bool down) {
        system.PrepareForUpdate();
        CHECK(SDL_SetJoystickVirtualButton(pad, index, down));
        SDL_UpdateJoysticks();
        system.Update();
    };
    frame(0, true);
    CHECK(state.IsButtonPressed(GameButton::A));
    const auto captured = state;
    frame(1, true);
    CHECK(!state.IsButtonPressed(GameButton::A) && state.IsButtonDown(GameButton::A));
    frame(0, false);
    CHECK(!state.IsButtonReleased(GameButton::A) && state.IsButtonDown(GameButton::A));
    frame(1, false);
    CHECK(state.IsButtonReleased(GameButton::A));
    CHECK(captured.IsButtonPressed(GameButton::A));
    CHECK(captured.Controller.GetButtonValue(SDL_GAMEPAD_BUTTON_SOUTH));
    const auto pump = [&] {
        system.PrepareForUpdate();
        SDL_Event e;
        while (SDL_PollEvent(&e)) system.ProcessEvent(e);
        system.Update();
    };
    frame(0, true);
    CHECK(SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, 32767));
    pump();
    CHECK(state.Controller.GetLeftStick().x > .99f);
    SDL_CloseJoystick(pad);
    CHECK(SDL_DetachVirtualJoystick(id));
    pump();
    CHECK(!state.Controller.GetIsConnected());
    CHECK(state.Controller.GetLeftStick().x == 0);
    CHECK(state.IsButtonReleased(GameButton::A));
    pump();
    CHECK(!state.IsButtonReleased(GameButton::A));
    const auto second = SDL_AttachVirtualJoystick(&desc);
    CHECK(second);
    pump();
    CHECK(state.Controller.GetIsConnected());
    system.Shutdown();
    CHECK(SDL_DetachVirtualJoystick(second));
    SDL_DestroyWindow(window);
    SDL_Quit();
}

} // namespace tests
