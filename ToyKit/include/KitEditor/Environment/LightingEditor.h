#pragma once

#include "KitDeveloper/ImGuiSystem.h"

namespace toy::kit {

//=============================================================================
// LightingEditor
//  シーンの環境設定を編集する。独立したパネルと SceneViewer の環境タブで描画処理を共有する。
//  光源はシーンが所有する。編集対象を外すときは SetEnvironment(nullptr) を呼ぶ。
//=============================================================================
class LightingEditor
{
public:
    explicit LightingEditor(Application& app) : mApp(app) {}
    LightingEditor(const LightingEditor&) = delete;
    LightingEditor& operator=(const LightingEditor&) = delete;

    void SetEnvironment(class SceneEnvironment* env);

    // 親パネルに保存操作がある場合は false を渡し、ファイル操作の重複を避ける。
    void DrawContents(bool showFileControls = true); // 呼び出し元のウィンドウまたはタブに描画
    // ファイルや BGM を操作しないツール用の環境プレビュー。
    static void DrawPreview(Application& app, SceneEnvironment& environment);
    void SetEnabled(bool enabled);
    bool IsEnabled() const { return bool(mPanel); }

private:
    void DrawPanel();
    void DrawBGM();
    void DrawPresets();
    std::string mNewPreset, mPendingPreset;
    bool mCreateFailed = false, mSwitchFailed = false;
    std::vector<std::string> mTracks;
    bool mPreviewFailed { false };

    SceneEnvironment* mEnvironment { nullptr };
    const char* mStatus            { "" };
    Application& mApp;
    ImGuiSystem::PanelHandle mPanel;
};

} // namespace toy::kit
