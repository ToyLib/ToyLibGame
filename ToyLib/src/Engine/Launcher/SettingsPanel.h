#pragma once

#include "SettingsFile.h"

#include <string>
#include <vector>

namespace toy::launcher
{

enum class SettingsPage
{
    Application,
    Renderer,
    Input
};

// 設定の編集画面 (Application / Renderer / InputConfig)
// 画面を移っても、保存するか元に戻すまで編集中の値を持ち続ける
// 項目は tools/settings_editor.py と揃える
class SettingsPanel
{
public:
    SettingsPanel();

    // 現在のウィンドウの残りの領域に、1ページ分を描く
    void Draw(SettingsPage page);

    bool IsDirty(SettingsPage page) const;
    bool HasUnsaved() const;

    // 変更したファイルをすべて保存する。失敗したら false で、failed にそのページが入る
    bool SaveAll(SettingsPage& failed);

private:
    // InputConfig の1行 (カンマ区切りで編集する)
    struct ButtonRow
    {
        std::string name;
        std::string keyboard;
        std::string gamepad;
    };

    SettingsFile& File(SettingsPage page);
    void ReadButtonRows();
    void WriteButtonRows();
    void DrawInputTable();
    bool Save(SettingsPage page);

    SettingsFile mApplication{"Application_Settings.json"};
    SettingsFile mRenderer{"Renderer_Settings.json"};
    SettingsFile mInput{"InputConfig.json"};
    std::vector<ButtonRow> mButtonRows;
};

} // namespace toy::launcher
