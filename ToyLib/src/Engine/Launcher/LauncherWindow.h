#pragma once

#include <span>

namespace toy::launcher
{

// ゲーム一覧のウィンドウ (Dear ImGui + SDL_Renderer)
//
// ゲームが選ばれるか閉じられるまで戻らない。戻る前にウィンドウと SDL を終了する。
//   selected  : 最初に選んでおく行
//   cancelled : ユーザーが閉じたら true
// 戻り値は選ばれた行。選ばれなかった場合は -1
int RunLauncherWindow(std::span<const char* const> labels, int selected, bool& cancelled);

} // namespace toy::launcher
