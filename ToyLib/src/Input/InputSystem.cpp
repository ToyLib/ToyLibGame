#include "InputDevices.h"
#include "Utils/Log.h"
#include "Input/InputSystem.h"
#include "Utils/JsonHelper.h"

#include <SDL3/SDL.h>
#include <cstring>

namespace toy {

//=============================================================
// 文字列 → SDL_Scancode 変換
//   - JSON の "keyboard": ["W", "Space"] などを SDL_Scancode に
//=============================================================
static SDL_Scancode StringToScancode(const std::string& name)
{
    static const std::unordered_map<std::string, SDL_Scancode> table = {
        // アルファベット
        {"A", SDL_SCANCODE_A}, {"B", SDL_SCANCODE_B}, {"C", SDL_SCANCODE_C},
        {"D", SDL_SCANCODE_D}, {"E", SDL_SCANCODE_E}, {"F", SDL_SCANCODE_F},
        {"G", SDL_SCANCODE_G}, {"H", SDL_SCANCODE_H}, {"I", SDL_SCANCODE_I},
        {"J", SDL_SCANCODE_J}, {"K", SDL_SCANCODE_K}, {"L", SDL_SCANCODE_L},
        {"M", SDL_SCANCODE_M}, {"N", SDL_SCANCODE_N}, {"O", SDL_SCANCODE_O},
        {"P", SDL_SCANCODE_P}, {"Q", SDL_SCANCODE_Q}, {"R", SDL_SCANCODE_R},
        {"S", SDL_SCANCODE_S}, {"T", SDL_SCANCODE_T}, {"U", SDL_SCANCODE_U},
        {"V", SDL_SCANCODE_V}, {"W", SDL_SCANCODE_W}, {"X", SDL_SCANCODE_X},
        {"Y", SDL_SCANCODE_Y}, {"Z", SDL_SCANCODE_Z},

        // 数字キー（メインキー列）
        {"Num0", SDL_SCANCODE_0}, {"Num1", SDL_SCANCODE_1},
        {"Num2", SDL_SCANCODE_2}, {"Num3", SDL_SCANCODE_3},
        {"Num4", SDL_SCANCODE_4}, {"Num5", SDL_SCANCODE_5},
        {"Num6", SDL_SCANCODE_6}, {"Num7", SDL_SCANCODE_7},
        {"Num8", SDL_SCANCODE_8}, {"Num9", SDL_SCANCODE_9},

        // 特殊キー
        {"Space",      SDL_SCANCODE_SPACE},
        {"Escape",     SDL_SCANCODE_ESCAPE},
        {"Enter",      SDL_SCANCODE_RETURN},
        {"Tab",        SDL_SCANCODE_TAB},
        {"LeftShift",  SDL_SCANCODE_LSHIFT},
        {"RightShift", SDL_SCANCODE_RSHIFT},
        {"LeftCtrl",   SDL_SCANCODE_LCTRL},
        {"RightCtrl",  SDL_SCANCODE_RCTRL},

        // 矢印キー
        {"Up",    SDL_SCANCODE_UP},
        {"Down",  SDL_SCANCODE_DOWN},
        {"Left",  SDL_SCANCODE_LEFT},
        {"Right", SDL_SCANCODE_RIGHT},
    };

    auto it = table.find(name);
    if (it != table.end())
    {
        return it->second;
    }

    toy::LogWarn("[InputSystem] Unknown key name in config: %s", name.c_str());
    return SDL_SCANCODE_UNKNOWN;
}

//=============================================================
// 文字列 → SDL_GamepadButton 変換（SDL3 Gamepad）
//   - JSON の "gamepad": ["A", "DPadUp"] を SDL_GamepadButton に
//=============================================================
static SDL_GamepadButton StringToPadButton(const std::string& name)
{
    static const std::unordered_map<std::string, SDL_GamepadButton> table = {
        {"A", SDL_GAMEPAD_BUTTON_SOUTH},
        {"B", SDL_GAMEPAD_BUTTON_EAST},
        {"X", SDL_GAMEPAD_BUTTON_WEST},
        {"Y", SDL_GAMEPAD_BUTTON_NORTH},

        {"LeftShoulder",  SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},  // L1
        {"RightShoulder", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, // R1

        {"Start", SDL_GAMEPAD_BUTTON_START},
        {"Back",  SDL_GAMEPAD_BUTTON_BACK},

        {"DPadUp",    SDL_GAMEPAD_BUTTON_DPAD_UP},
        {"DPadDown",  SDL_GAMEPAD_BUTTON_DPAD_DOWN},
        {"DPadLeft",  SDL_GAMEPAD_BUTTON_DPAD_LEFT},
        {"DPadRight", SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    };

    auto it = table.find(name);
    if (it != table.end())
    {
        return it->second;
    }
    
    toy::LogWarn("[InputSystem] Unknown gamepad button name in config: %s", name.c_str());
    return SDL_GAMEPAD_BUTTON_INVALID;
}

//=============================================================
// 文字列 → GameButton 変換
//   - JSON の "A", "KeyW" を論理ボタン enum に変換
//=============================================================
static bool StringToGameButton(const std::string& name, GameButton& out)
{
    static const std::unordered_map<std::string, GameButton> table =
    {
        {"A", GameButton::A},
        {"B", GameButton::B},
        {"X", GameButton::X},
        {"Y", GameButton::Y},
        {"L1", GameButton::L1},
        {"L2", GameButton::L2},
        {"R1", GameButton::R1},
        {"R2", GameButton::R2},
        {"Start",  GameButton::Start},
        {"Select", GameButton::Select},
        {"DPadUp",    GameButton::DPadUp},
        {"DPadDown",  GameButton::DPadDown},
        {"DPadLeft",  GameButton::DPadLeft},
        {"DPadRight", GameButton::DPadRight},
        {"KeyW", GameButton::KeyW},
        {"KeyA", GameButton::KeyA},
        {"KeyS", GameButton::KeyS},
        {"KeyD", GameButton::KeyD},
    };

    auto it = table.find(name);
    if (it == table.end())
    {
        return false;
    }
    
    out = it->second;
    return true;
}

//=============================================================
// KeyboardState 実装
//=============================================================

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

//=============================================================
// InputState ラッパ
//   - ゲーム側からは InputSystem を意識せず GameButton ベースで扱える
//=============================================================

bool InputState::IsButtonDown(GameButton btn) const
{
    return mOwner && mOwner->IsButtonDown(btn);
}

bool InputState::IsButtonPressed(GameButton btn) const
{
    return mOwner && mOwner->IsButtonPressed(btn);
}

bool InputState::IsButtonReleased(GameButton btn) const
{
    return mOwner && mOwner->IsButtonReleased(btn);
}

void InputState::SetOwner(class InputSystem* inputSystem)
{
    mOwner = inputSystem;
}

//=============================================================
// InputSystem::Initialize (SDL3)
//   - キーボード／Gamepad の初期状態セット
//   - テキスト入力モード OFF
//=============================================================
InputSystem::InputSystem() = default;
InputSystem::~InputSystem() = default;

bool InputSystem::Initialize(SDL_Window* window)
{
    Shutdown();
    mWindow = window;
    mDevices = std::make_unique<detail::InputDevices>();
    mDevices->Initialize(window, mState);
    mState.SetOwner(this);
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
    if (mDevices) mDevices->Sample(mState, editorFocused);
}

//=============================================================
// ボタンコンフィグ読み込み (JSON)
//   - "buttons" オブジェクトを走査して、
//     各 GameButton に keyboard / gamepad バインドを登録
//=============================================================
bool InputSystem::LoadButtonConfig(const std::string& defaultPath, const std::string& userPath)
{
    //---------------------------------------------------------
    // デフォルト設定を読み込み、実行環境ごとの設定ファイル(userPath)で上書き。
    // userPath が無ければデフォルト値で新規生成する。
    //---------------------------------------------------------
    nlohmann::json root;
    if (!JsonHelper::LoadWithUserOverride(defaultPath, userPath, root))
    {
        toy::LogError("[InputSystem] Failed to open button config: %s", defaultPath.c_str());
        return false;
    }

    if (!root.contains("buttons") || !root["buttons"].is_object())
    {
        toy::LogError("[InputSystem] 'buttons' object not found in: %s", defaultPath.c_str());
        return false;
    }

    const auto& buttonsObj = root["buttons"];

    // 既存のバインドをクリア
    for (auto& b : mButtonBindings)
    {
        b.label.clear();
        b.Keyboard.clear();
        b.Gamepad.clear();
    }

    // "buttons": { "A": { "keyboard": [...], "gamepad": [...] }, ... }
    for (auto it = buttonsObj.begin(); it != buttonsObj.end(); ++it)
    {
        const std::string       buttonName = it.key();
        const nlohmann::json&   buttonJson = it.value();

        GameButton gb;
        if (!StringToGameButton(buttonName, gb))
        {
            toy::LogWarn("[InputSystem] Unknown GameButton in config: %s", buttonName.c_str());
            continue;
        }

        auto idx = static_cast<size_t>(gb);
        ButtonBinding& binding = mButtonBindings[idx];

        // キーボード側
        std::vector<std::string> keyNames;
        if (JsonHelper::GetStringArray(buttonJson, "keyboard", keyNames))
        {
            for (const auto& keyName : keyNames)
            {
                SDL_Scancode sc = StringToScancode(keyName);
                if (sc != SDL_SCANCODE_UNKNOWN)
                {
                    if (binding.Keyboard.empty()) binding.label = keyName;
                    binding.Keyboard.push_back(sc);
                }
            }
        }

        // ゲームパッド側（トリガーはここでは扱わない）
        std::vector<std::string> padNames;
        if (JsonHelper::GetStringArray(buttonJson, "gamepad", padNames))
        {
            for (const auto& padName : padNames)
            {
                SDL_GamepadButton b = StringToPadButton(padName);
                if (b != SDL_GAMEPAD_BUTTON_INVALID)
                {
                    if (binding.Gamepad.empty())
                    {
                        if (!binding.label.empty()) binding.label += " / ";
                        binding.label += padName;
                    }
                    binding.Gamepad.push_back(b);
                }
            }
        }
    }

    toy::Log("[InputSystem] Loaded button config: %s (override: %s)", defaultPath.c_str(), userPath.c_str());
    return true;
}

//=============================================================
// 論理ボタン問い合わせ（Down / Pressed / Released）
//   - キーボード + Gamepad のバインドをまとめて判定
//   - IsButtonDown は「押しっぱ + 押した瞬間」両方を true にする
//=============================================================
namespace {

// 複数の割り当てがある場合、各入力の変化を個別に判定する。
template<class Predicate>
bool MatchesBinding(const InputState& state, const ButtonBinding& binding, GameButton button, Predicate matches)
{
    for (auto key : binding.Keyboard)
    {
        if (matches(state.Keyboard.GetKeyState(key)))
        {
            return true;
        }
    }

    for (auto pad : binding.Gamepad)
    {
        if (matches(state.Controller.GetButtonState(pad)))
        {
            return true;
        }
    }

    if (button == GameButton::L2 || button == GameButton::R2)
    {
        return matches(state.Controller.GetTriggerState(button == GameButton::L2));
    }

    return false;
}

} // namespace

bool InputSystem::IsButtonDown(GameButton button) const
{
    const auto& binding = mButtonBindings[static_cast<size_t>(button)];
    if (MatchesBinding(mState, binding, button, [](ButtonState s) { return s == EPressed || s == EHeld; }))
    {
        return true;
    }

    // --- 右スティックを WASD としても扱う ---
    const Vector2& rs = mState.Controller.GetRightStick();
    constexpr float threshold = 0.3f;
    switch (button)
    {
    case GameButton::KeyW: return rs.y > threshold;
    case GameButton::KeyS: return rs.y < -threshold;
    case GameButton::KeyD: return rs.x > threshold;
    case GameButton::KeyA: return rs.x < -threshold;
    default: return false;
    }
}

bool InputSystem::IsButtonPressed(GameButton button) const
{
    const auto& binding = mButtonBindings[static_cast<size_t>(button)];
    return MatchesBinding(mState, binding, button, [](ButtonState s) { return s == EPressed; });
}

bool InputSystem::IsButtonReleased(GameButton button) const
{
    const auto& binding = mButtonBindings[static_cast<size_t>(button)];
    return MatchesBinding(mState, binding, button, [](ButtonState s) { return s == EReleased; });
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
