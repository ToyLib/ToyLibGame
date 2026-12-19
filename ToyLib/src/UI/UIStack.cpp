#include "UI/UIStack.h"
#include "UI/UIScreen.h"
#include <algorithm>

namespace toy {

UIScreen* UIStack::Entry::Resolve() const
{
    return static_cast<UIScreen*>(handle.Resolve());
}

void UIStack::Erase(UIScreen* screen)
{
    std::erase_if(mScreens, [screen](const Entry& entry) {
        auto* current = entry.Resolve();
        return !current || current == screen;
    });
}

void UIStack::Push(UIScreen* screen)
{
    if (!screen || screen->GetState() == Actor::State::Dead) return;
    Erase(screen);
    mScreens.push_back({screen->GetHandle(), ++mSerial});
    RefreshFocus();
}

void UIStack::Remove(UIScreen* screen)
{
    Erase(screen);
    RefreshFocus();
}

void UIStack::RemoveWithoutNotify(UIScreen* screen)
{
    if (mFocused.Resolve() == screen) mFocused = {};
    Remove(screen);
}

void UIStack::Clear()
{
    const auto screens = mScreens;
    for (auto it = screens.rbegin(); it != screens.rend(); ++it)
        if (auto* screen = it->Resolve()) screen->Hide();
    RefreshFocus();
}

bool UIStack::Contains(const UIScreen* screen) const
{
    return screen && std::any_of(mScreens.begin(), mScreens.end(),
        [screen](const Entry& entry) { return entry.Resolve() == screen; });
}

UIScreen* UIStack::GetTop() const
{
    for (auto it = mScreens.rbegin(); it != mScreens.rend(); ++it)
        if (auto* screen = it->Resolve()) return screen;
    return nullptr;
}

bool UIStack::ProcessInput(const InputState& state)
{
    mInputCaptured = false;
    RefreshFocus();
    const auto snapshot = mScreens;
    const auto start = mSerial;
    for (auto it = snapshot.rbegin(); it != snapshot.rend(); ++it)
    {
        auto* screen = it->Resolve();
        // 閉じて再登録した画面にも、開くきっかけになった入力を送らない。
        if (!screen || std::none_of(mScreens.begin(), mScreens.end(),
            [&](const Entry& entry) { return entry.serial == it->serial; })) continue;
        const bool modal = screen->IsModal();
        screen->DispatchInput(state);
        RefreshFocus();
        if (modal || std::any_of(mScreens.begin(), mScreens.end(), [start](const Entry& entry) {
            auto* added = entry.Resolve();
            return entry.serial > start && added && added->IsModal();
        }))
        {
            mInputCaptured = true;
            break;
        }
    }
    mInputCaptured = mInputCaptured || HasActiveModal();
    return mInputCaptured;
}

bool UIStack::IsGamePaused() const
{
    for (const auto& entry : mScreens)
        if (auto* s = entry.Resolve(); s && s->PausesGame()) return true;
    return false;
}

bool UIStack::HasActiveModal() const
{
    for (const auto& entry : mScreens)
        if (auto* s = entry.Resolve(); s && s->IsModal()) return true;
    return false;
}

void UIStack::RefreshFocus()
{
    // 通知中の Push / Remove はこのループで吸収する。通知のたびに先頭を取り直す。
    if (mRefreshing) return;
    mRefreshing = true;
    for (;;)
    {
        Erase(nullptr);
        auto* previous = static_cast<UIScreen*>(mFocused.Resolve());
        auto* top = GetTop();
        if (previous == top) break;
        if (previous)
        {
            mFocused = {};
            previous->SetFocus(false);
        }
        else if (top)
        {
            mFocused = top->GetHandle();
            top->SetFocus(true);
        }
    }
    int depth = 0;
    for (const auto& entry : mScreens)
    {
        auto* screen = entry.Resolve();
        if (screen->mDepth != ++depth) screen->ApplyStackDepth(depth);
    }
    mRefreshing = false;
}

} // namespace toy
