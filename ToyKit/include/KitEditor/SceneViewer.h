#pragma once

#include "UI/UIScreen.h"
#include "Engine/Debug/ImGuiSystem.h"
#include <memory>

namespace toy::kit {

struct SceneDesc;
class IScene;

// UIStack のモーダル画面として入力とゲーム進行を止める。
// SceneDesc の所有者は Scene。シーン切り替え前に GameFlow が Close する。
class SceneViewer final : public toy::UIScreen
{
public:
    explicit SceneViewer(toy::Application* app);
    ~SceneViewer() override;
    void Open(IScene& owner);
    void Close();

private:
    void DrawPanel();
    void DrawMarker();

    struct Session;
    std::unique_ptr<Session> mSession;
    ImGuiSystem::PanelHandle mPanel;
    ImGuiSystem::PanelHandle mMarker;
    const SceneDesc* mScene = nullptr;
};

} // namespace toy::kit
