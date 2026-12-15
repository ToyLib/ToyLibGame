#pragma once

#include "UI/UIScreen.h"
#include "Engine/Developer/ImGuiSystem.h"
#include <memory>

namespace toy::kit {

class IScene;

// 地形・配置編集中は UIStack で停止。環境タブは再生中にも使える。
// SceneDesc の所有者は Scene。シーン切り替え前に GameFlow が Close する。
class SceneViewer final : public toy::UIScreen
{
public:
    explicit SceneViewer(toy::Application* app);
    ~SceneViewer() override;
    void Open(IScene& owner);
    bool IsOpen() const { return mSession != nullptr; }
    void Close();

private:
    enum class SceneEditorTab { Stage, Layout, Environment };
    void SelectTab(SceneEditorTab tab);
    void SetPaused(bool paused);
    void DrawPanel();
    SceneEditorTab mTab = SceneEditorTab::Layout;
    void DrawMarker();

    struct Session;
    std::unique_ptr<Session> mSession;
    ImGuiSystem::PanelHandle mPanel;
    ImGuiSystem::PanelHandle mMarker;
};

} // namespace toy::kit
