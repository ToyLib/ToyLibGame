#pragma once

#include <span>

namespace toy::launcher
{

// ゲーム一覧のウィンドウ (Dear ImGui + SDL_Renderer)
//
// ゲームが選ばれるか閉じられるまで戻らない。戻る前にウィンドウと SDL を終了する。
//   tools     : 左のメニューの「ツール」に出す項目
//   selected  : 最初に選んでおく行
//   cancelled : ユーザーが閉じたら true
// 戻り値は選ばれた行。ツールはゲームの後ろに続く番号。選ばれなかった場合は -1
int RunLauncherWindow(std::span<const char* const> labels, std::span<const char* const> tools,
                      int selected, bool& cancelled, const char* title);

} // namespace toy::launcher
