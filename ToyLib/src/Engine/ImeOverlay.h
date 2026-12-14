#pragma once

#include <SDL3/SDL.h>
#include <imgui.h>
#include <string>

namespace toy {

// ImGui は確定した文字だけを描く。未確定の文字列は各ウィンドウの
// 入力カーソルに重ね、変換候補の一覧は OS に任せる。
class ImeOverlay
{
public:
    static void SetHint(); // SDL_Init の前に呼ぶ。

    // SDL バックエンド初期化後に一度だけ登録し、コンテキストと同じ期間保持する。
    void Install(SDL_Window* window);
    void ProcessEvent(const SDL_Event& event);
    void Draw() const;

private:
    SDL_Window* mWindow = nullptr;
    std::string mText;
    int mStart = -1;
    int mLength = -1;
    ImGuiPlatformImeData mImeData;
    decltype(ImGuiPlatformIO::Platform_SetImeDataFn) mSetImeData = nullptr;
};

} // namespace toy
