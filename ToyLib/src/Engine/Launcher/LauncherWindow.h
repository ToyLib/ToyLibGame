#pragma once

#include <span>

namespace toy::launcher
{
struct ToolRow
{
    const char* label;
    bool separatorBefore;
};

struct GameRow
{
    const char* label;
    const char* badge;
};

//=============================================================================
// RunLauncherWindow
//  ゲームまたはツールの選択を待ち、ウィンドウと SDL を終了してから選択行を返す。
//  selected は初期選択行。メニューの tools にはゲーム一覧に続く番号を割り当てる。
//  選択がなければ -1 を返し、ユーザーが閉じた場合は cancelled を true にする。
//=============================================================================
int RunLauncherWindow(std::span<const GameRow> labels, std::span<const ToolRow> tools,
                      int selected, bool& cancelled, const char* title);

} // namespace toy::launcher
