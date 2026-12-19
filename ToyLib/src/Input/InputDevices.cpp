#include "InputDevices.h"
#include "InputFilter.h"
#include <algorithm>
#include <cstring>

namespace toy::detail {

void InputDevices::OpenPad()
{
    int count = 0;
    auto* ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count && !mGamepad; ++i)
        mGamepad = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

void InputDevices::ClosePad()
{
    if (mGamepad) SDL_CloseGamepad(mGamepad);
    mGamepad = nullptr;
}

void InputDevices::Initialize(SDL_Window* window, InputState& state)
{
    mWindowId = window ? SDL_GetWindowID(window) : 0;
    state.Mouse = {};
    if (window && SDL_GetMouseFocus() == window)
    {
        auto& mouse = state.Mouse;
        mouse.mButtons = SDL_GetMouseState(&mouse.mPosition.x, &mouse.mPosition.y);
        mouse.mPreviousButtons = mouse.mButtons;
    }

    // キーボード状態取得
    int numKeys = 0;
    const bool* keys = SDL_GetKeyboardState(&numKeys);
    state.Keyboard.mCurrState =
        reinterpret_cast<const Uint8*>(keys);
    std::memset(state.Keyboard.mPrevState, 0,
                sizeof(state.Keyboard.mPrevState));

    OpenPad();
    state.Controller.mIsConnected = mGamepad != nullptr;
}

namespace {

SDL_MouseButtonFlags MouseButtonMask(Uint8 button)
{
    return button >= 1 && button <= 32 ? SDL_BUTTON_MASK(button) : 0;
}

} // namespace

void InputDevices::ProcessEvent(const SDL_Event& event, InputState& state)
{
    if (event.type == SDL_EVENT_GAMEPAD_REMOVED && mGamepad &&
        event.gdevice.which == SDL_GetGamepadID(mGamepad))
    {
        ClosePad();
        OpenPad();
    }
    if (event.type == SDL_EVENT_GAMEPAD_ADDED && !mGamepad) OpenPad();

    if (mWindowId == 0)
    {
        return;
    }

    auto& mouse = state.Mouse;
    switch (event.type)
    {
        case SDL_EVENT_MOUSE_MOTION:
            if (event.motion.windowID == mWindowId)
            {
                mouse.mPosition = Vector2(event.motion.x, event.motion.y);
                mouse.mDelta += Vector2(event.motion.xrel, event.motion.yrel);
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.windowID == mWindowId)
            {
                mouse.mPosition = Vector2(event.button.x, event.button.y);
                const auto mask = MouseButtonMask(event.button.button);
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                {
                    mouse.mButtons |= mask;
                }
                else
                {
                    mouse.mButtons &= ~mask;
                }
            }
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            if (event.wheel.windowID == mWindowId)
            {
                const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
                mouse.mPosition = Vector2(event.wheel.mouse_x, event.wheel.mouse_y);
                mouse.mWheelDelta += Vector2(event.wheel.x * direction, event.wheel.y * direction);
            }
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (event.window.windowID == mWindowId)
            {
                mouse.mButtons = 0;
                mouse.mDelta = Vector2::Zero;
                mouse.mWheelDelta = Vector2::Zero;
            }
            break;

        default:
            break;
    }
}

void InputDevices::Sample(InputState& state, bool editorFocused)
{
    // SDL のキーボード状態は全ウィンドウで共有される。エディタで入力した
    // 文字や Esc をゲームへ渡さず、ツールの開閉キーだけは両方で受け付ける。
    const auto* keys = reinterpret_cast<const Uint8*>(SDL_GetKeyboardState(nullptr));
    auto& keyboard = state.Keyboard;
    if (editorFocused)
    {
        for (int i = 0; i < SDL_SCANCODE_COUNT; ++i)
        {
            if (i == SDL_SCANCODE_F3 || i == SDL_SCANCODE_F7 ||
                i == SDL_SCANCODE_F9 || i == SDL_SCANCODE_F10)
            {
                mEditorKeys[i] = keys[i];
            }
            else
            {
                keyboard.mPrevState[i] = 0;
            }
        }
    }
    keyboard.mCurrState = editorFocused ? mEditorKeys : keys;

    auto& pad = state.Controller;
    pad.mIsConnected = mGamepad != nullptr;
    if (!mGamepad)
    {
        // 前フレーム値を残し、切断時にも一度だけ解放を通知する。
        std::fill_n(pad.mCurrButtons, SDL_GAMEPAD_BUTTON_COUNT, 0);
        pad.mLeftStick = pad.mRightStick = Vector2::Zero;
        pad.mLeftTrigger = pad.mRightTrigger = 0;
        return;
    }
    {
        // ボタン状態取得
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i)
        {
            state.Controller.mCurrButtons[i] =
                SDL_GetGamepadButton(
                    mGamepad,
                    static_cast<SDL_GamepadButton>(i)
                );
        }

        // トリガー（0〜1 に正規化）
        state.Controller.mLeftTrigger =
            FilterTrigger(SDL_GetGamepadAxis(mGamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
        state.Controller.mRightTrigger =
            FilterTrigger(SDL_GetGamepadAxis(mGamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));

        // 左スティック
        int x = SDL_GetGamepadAxis(mGamepad, SDL_GAMEPAD_AXIS_LEFTX);
        int y = -SDL_GetGamepadAxis(mGamepad, SDL_GAMEPAD_AXIS_LEFTY);
        state.Controller.mLeftStick = FilterStick(x, y);

        // 右スティック
        x = SDL_GetGamepadAxis(mGamepad, SDL_GAMEPAD_AXIS_RIGHTX);
        y = -SDL_GetGamepadAxis(mGamepad, SDL_GAMEPAD_AXIS_RIGHTY);
        state.Controller.mRightStick = FilterStick(x, y);
    }
}

} // namespace toy::detail
