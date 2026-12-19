#pragma once
#include "Engine/Core/Actor.h"
#include <cstdint>

#include <vector>

namespace toy {

class UIScreen;

//==============================================================
// UIStack
//------------------------------------------------------------------------------
// UIScreen を積み重ねて管理し、入力の配送とフォーカスを制御する。
// Application が 1 つ保持する（GetUIStack()）。
//
// 入力の流れ（Application::ProcessInput）
//   1. UIStack::ProcessInput : 最前面から順に UIScreen へ配送
//                              Modal な画面に当たったらそこで止める
//   2. 通常 Actor            : UI が入力を占有していなければ配送
//                              （Actor::SetAlwaysReceiveInput(true) は常に配送）
//   3. ゲーム側のフック      : 占有時は ProcessCapturedInput、通常は ProcessInput へ配送
//
// 一時停止（Application::UpdateFrame / GameFlow::Update）
//   IsGamePaused() の間は TimeOfDay・物理・通常 Actor・Scene の更新を止める
//   （UIScreen と Actor::SetUpdateWhilePaused(true) の Actor は更新する）
//
// ・画面の所有権は登録元に残る。UIStack は入力とフォーカスの管理に必要な参照だけを保持する。
//==============================================================
class UIStack
{
public:
    UIStack() = default;
    ~UIStack() = default;

    UIStack(const UIStack&) = delete;
    UIStack& operator=(const UIStack&) = delete;

    //--------------------------------------------------------------------------
    // Stack 操作
    //--------------------------------------------------------------------------
    // 既に積まれていれば最前面へ移動する
    void Push(UIScreen* screen);
    void Remove(UIScreen* screen);
    void Clear();

    bool Contains(const UIScreen* screen) const;
    bool IsEmpty() const { return GetTop() == nullptr; }

    // 最前面（Dead は除く）
    UIScreen* GetTop() const;

    //--------------------------------------------------------------------------
    // Input
    //--------------------------------------------------------------------------
    // UIScreen へ入力を配送する。戻り値：このフレームの入力を UI が占有したか
    bool ProcessInput(const struct InputState& state);

    // 直近の ProcessInput で UI が入力を占有したか
    bool IsInputCaptured() const { return mInputCaptured; }

    //--------------------------------------------------------------------------
    // Pause
    //--------------------------------------------------------------------------
    // PausesGame な画面が積まれているか（ゲームの更新を止めるべきか）
    bool IsGamePaused() const;

private:
    friend class UIScreen;

    // 破棄中の UIScreen から呼ぶ（仮想関数を呼ばない）
    void RemoveWithoutNotify(UIScreen* screen);

    bool HasActiveModal() const;
    void RefreshFocus();

    struct Entry
    {
        ActorHandle handle;
        uint64_t serial;
        UIScreen* Resolve() const;
    };
    void Erase(UIScreen* screen);
    std::vector<Entry> mScreens; // 末尾が最前面
    ActorHandle mFocused;
    uint64_t mSerial{};
    bool mRefreshing{};
    bool mInputCaptured    { false };
};

} // namespace toy
