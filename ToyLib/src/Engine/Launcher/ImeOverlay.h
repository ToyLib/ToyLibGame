#pragma once

#include <SDL3/SDL.h>

// IME で変換中 (未確定) の文字列の表示
// Dear ImGui は描画しないので、入力カーソルの位置に重ねて自前で描く
// (変換候補の一覧は OS のものが出る)
namespace toy::launcher
{

// 変換中の文字列はアプリで描くことを SDL に伝える (SDL_Init の前に呼ぶ)
void SetImeHint();

// 入力カーソルの位置を受け取るため、ImGui のバックエンドの処理を包む
// (ImGui_ImplSDL3 の初期化の後に呼ぶ)
void InstallImeHook();

void HandleCompositionEvent(const SDL_Event& event);

// 毎フレーム、入力欄を描いた後に呼ぶ
void DrawComposition();

} // namespace toy::launcher
