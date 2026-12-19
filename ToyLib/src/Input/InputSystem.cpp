#include "InputDevices.h"
#include "InputBindings.h"
#include <cstring>

namespace toy {

bool KeyboardState::GetKeyValue(SDL_Scancode keyCode) const
{
    return mCurrState[keyCode] == 1;
}

namespace {

constexpr ButtonState ButtonTransition(bool previous, bool current)
{
    if (current)
    {
        return previous ? EHeld : EPressed;
    }
    return previous ? EReleased : ENone;
}

static_assert(ButtonTransition(false, false) == ENone);
static_assert(ButtonTransition(false, true) == EPressed);
static_assert(ButtonTransition(true, true) == EHeld);
static_assert(ButtonTransition(true, false) == EReleased);

} // namespace

ButtonState KeyboardState::GetKeyState(SDL_Scancode keyCode) const
{
    return ButtonTransition(mPrevState[keyCode], mCurrState[keyCode]);
}

namespace {

SDL_MouseButtonFlags MouseButtonMask(Uint8 button)
{
    return button >= 1 && button <= 32 ? SDL_BUTTON_MASK(button) : 0;
}

} // namespace

bool MouseState::GetButtonValue(Uint8 button) const
{
    return (mButtons & MouseButtonMask(button)) != 0;
}

ButtonState MouseState::GetButtonState(Uint8 button) const
{
    const bool wasDown = (mPreviousButtons & MouseButtonMask(button)) != 0;
    return ButtonTransition(wasDown, GetButtonValue(button));
}

//=============================================================
// ControllerState 実装（SDL3 Gamepad）
//=============================================================

bool ControllerState::GetButtonValue(SDL_GamepadButton button) const
{
    return mCurrButtons[button] == 1;
}

ButtonState ControllerState::GetButtonState(SDL_GamepadButton button) const
{
    return ButtonTransition(mPrevButtons[button], mCurrButtons[button]);
}

ButtonState ControllerState::GetTriggerState(bool isLeft) const
{
    constexpr float threshold = 0.5f; // 押した扱いにするしきい値（0〜1）

    const float prev = isLeft ? mPrevLeftTrigger  : mPrevRightTrigger;
    const float curr = isLeft ? mLeftTrigger      : mRightTrigger;

    return ButtonTransition(prev >= threshold, curr >= threshold);
}

bool InputState::IsButtonDown(GameButton button) const
{
    const auto value = mButtons.at(static_cast<size_t>(button));
    return value == EPressed || value == EHeld;
}

bool InputState::IsButtonPressed(GameButton button) const
{
    return mButtons.at(static_cast<size_t>(button)) == EPressed;
}

bool InputState::IsButtonReleased(GameButton button) const
{
    return mButtons.at(static_cast<size_t>(button)) == EReleased;
}

InputSystem::InputSystem() : mBindings(std::make_unique<detail::InputBindings>()) {}
InputSystem::~InputSystem() = default;

bool InputSystem::Initialize(SDL_Window* window)
{
    Shutdown();
    mWindow = window;
    mDevices = std::make_unique<detail::InputDevices>();
    mDevices->Initialize(window, mState);
    if (window) SDL_StopTextInput(window);
    return true;
}

void InputSystem::Shutdown()
{
    mDevices.reset();
    mState = {};
    mWindow = nullptr;
    mTextInputMode = false;
}

//=============================================================
// フレーム更新前処理
//   - 前フレームの状態を Prev にコピーしておく
//=============================================================
void InputSystem::PrepareForUpdate()
{
    auto& mouse = mState.Mouse;
    mouse.mPreviousButtons = mouse.mButtons;
    mouse.mDelta = Vector2::Zero;
    mouse.mWheelDelta = Vector2::Zero;

    std::memcpy(mState.Keyboard.mPrevState,
                mState.Keyboard.mCurrState,
                sizeof(mState.Keyboard.mPrevState));

    std::memcpy(mState.Controller.mPrevButtons,
                mState.Controller.mCurrButtons,
                sizeof(mState.Controller.mPrevButtons));

    // 押下と解放を判定するため、更新前のトリガー値を保存する。
    mState.Controller.mPrevLeftTrigger  = mState.Controller.mLeftTrigger;
    mState.Controller.mPrevRightTrigger = mState.Controller.mRightTrigger;
}

void InputSystem::ProcessEvent(const SDL_Event& event)
{
    if (mDevices) mDevices->ProcessEvent(event, mState);
}

void InputSystem::Update(bool editorFocused)
{
    if (!mDevices) return;
    mDevices->Sample(mState, editorFocused);
    for (size_t i = 0; i < mState.mButtons.size(); ++i)
    {
        const auto button = static_cast<GameButton>(i);
        mState.mButtons[i] = ButtonTransition(mState.IsButtonDown(button), mBindings->Down(mState, button));
    }
}

bool InputSystem::LoadButtonConfig(const std::string& defaultPath, const std::string& userPath)
{
    return mBindings->Load(defaultPath, userPath);
}

std::string InputSystem::ButtonLabel(GameButton button) const
{
    return mBindings->Label(button);
}

//=============================================================
// テキスト入力モード切り替え
//   - true  : SDL_StartTextInput
//   - false : SDL_StopTextInput
//   - すでに同じ状態なら何もしない
//=============================================================
void InputSystem::SetTextInputMode(bool enabled)
{
    if (enabled == mTextInputMode)
    {
        return;
    }
    mTextInputMode = enabled;

    if (enabled)
    {
        SDL_StartTextInput(mWindow);
    }
    else
    {
        SDL_StopTextInput(mWindow);
    }
}

} // namespace toy
