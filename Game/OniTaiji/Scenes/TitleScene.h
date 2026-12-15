#pragma once

#include "KitCore/IScene.h"
#include "ToyLib.h"
#include <iostream>
#include <memory>

namespace onitaiji {

class TitleScene : public toy::kit::IScene
{
public:
    const char* GetSceneID() const override { return "Title"; }
    TitleScene();

    void ProcessInput(const struct toy::InputState& input) override;

    // タイトル / ストーリー中はポーズメニューを開かない
    bool AllowsPause() const override { return false; }
    void Update(float deltaTime) override;
protected:
    void DefineEnvironment() override;
    void DefineWorld() override;
    void UnloadScene() override;
private:
    toy::MeshComponent* mLogoMesh;
    toy::Actor* mLogoActor;
    toy::ChoiceListActor* mMenu = nullptr;
    float mColor;
};

} // namespace onitaiji
