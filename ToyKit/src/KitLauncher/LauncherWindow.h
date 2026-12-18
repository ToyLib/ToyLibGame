#pragma once

#include <span>
#include <string_view>

namespace toy::launcher
{
struct LaunchRow
{
    std::string_view id;
    const char* label;
    const char* badge { nullptr };
    bool separatorBefore { false };
    const char* frameworkBadge { nullptr };
    bool sandbox { false };
};

//=============================================================================
// RunLauncherWindow
//  ゲームまたはツールの選択を待ち、ウィンドウと SDL を終了してから選択行を返す。
//  selected は初期選択行。tools にはゲーム一覧に続く番号を割り当てる。
//  選択がなければ -1 を返し、ユーザーが閉じた場合は cancelled を true にする。
//=============================================================================
int RunLauncherWindow(std::span<const LaunchRow> labels, std::span<const LaunchRow> tools,
                      int selected, bool& cancelled, const char* title);

} // namespace toy::launcher
