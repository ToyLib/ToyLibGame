#pragma once

#include "Engine/Developer/ImGuiSystem.h"

namespace toy::kit {

// 環境設定を編集する非モーダルの開発用パネル。光源の所有権はシーンに残す。
class LightingEditor
{
public:
    explicit LightingEditor(Application& app) : mApp(app) {}
    LightingEditor(const LightingEditor&) = delete;
    LightingEditor& operator=(const LightingEditor&) = delete;

    void SetEnvironment(class SceneEnvironment* env);
    void DrawContents(bool showFileControls = true); // 呼び出し元のウィンドウまたはタブに描画
    void SetEnabled(bool enabled);
    bool IsEnabled() const { return bool(mPanel); }

private:
    void DrawPanel();
    void DrawBGM();
    std::vector<std::string> mTracks;
    bool mPreviewFailed = false;

    SceneEnvironment* mEnvironment = nullptr;
    const char* mStatus = "";
    Application& mApp;
    ImGuiSystem::PanelHandle mPanel;
};

} // namespace toy::kit
