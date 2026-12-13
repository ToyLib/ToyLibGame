#pragma once

#include "UI/UIScreen.h"
#include <memory>

namespace toy { class SpriteComponent; }

namespace toy::kit {

struct SceneDesc;

// UIStack のモーダル画面として入力とゲーム進行を止める。
// SceneDesc の所有者は Scene。シーン切り替え前に GameFlow が Close する。
class SceneViewer final : public toy::UIScreen
{
public:
    explicit SceneViewer(toy::Application* app);
    ~SceneViewer() override;
    void Open(const SceneDesc& scene);
    void Close();
    void UpdateActor(float deltaTime) override;

private:
    struct Panel;
    std::unique_ptr<Panel> mPanel;
    toy::SpriteComponent* mSprite;
    const SceneDesc* mScene = nullptr;
};

} // namespace toy::kit
