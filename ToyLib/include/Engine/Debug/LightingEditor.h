#pragma once

#include "Engine/Debug/ImGuiSystem.h"

namespace toy {

// F9 で開閉する非モーダルの開発用パネル。光源の所有権はシーンに残す。
class LightingEditor
{
public:
    explicit LightingEditor(Application& app) : mApp(app) {}
    LightingEditor(const LightingEditor&) = delete;
    LightingEditor& operator=(const LightingEditor&) = delete;

    void SetEnvironment(class SceneEnvironment* env) { mEnvironment = env; mStatus = ""; }
    void ProcessInput(const struct InputState& state);
    void SetEnabled(bool enabled);
    bool IsEnabled() const { return bool(mPanel); }

private:
    void DrawPanel();

    SceneEnvironment* mEnvironment = nullptr;
    const char* mStatus = "";
    Application& mApp;
    ImGuiSystem::PanelHandle mPanel;
};

} // namespace toy
