#pragma once

#include "json.hpp"

#include <string>

namespace toy::launcher
{

// 1つの設定ファイル (デフォルト値 + 実行環境ごとの上書き) の編集中の状態
// 画面に無い項目やキーの順序を保てるように ordered_json で持つ
struct SettingsFile
{
    const char* fileName; // "Application_Settings.json" など

    nlohmann::ordered_json data;
    std::string error;    // 読み書きのエラー (無ければ空)
    bool loaded = false;  // false の間は保存しない (壊れたファイルを上書きしない)
    bool dirty = false;   // 未保存の変更がある
};

// デフォルト値に Game/Settings/System/ の内容を重ねて読み込む
void LoadSettingsFile(SettingsFile& file);

// デフォルト値を読み込む (保存はしない)
void LoadDefaultSettings(SettingsFile& file);

// Game/Settings/System/ に保存する。開発ビルドではソースツリー側にも書き出す
bool SaveSettingsFile(SettingsFile& file);

} // namespace toy::launcher
