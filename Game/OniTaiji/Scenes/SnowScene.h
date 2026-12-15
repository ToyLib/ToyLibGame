#pragma once

#include "FieldSceneBase.h"

namespace onitaiji {

class SnowScene : public FieldSceneBase
{
public:
    const char* GetSceneID() const override { return "Snow"; }
    void Update(float deltaTime) override;
    std::vector<toy::kit::PauseMenuItem> GetPauseMenuItems() override;

protected:
    void DefineEnvironment() override;
    void DefineWorld() override;
    void DefineUI() override;

private:
    toy::TextSpriteComponent* mTextComp = nullptr;
    toy::ConfirmDialogActor* mConfirm = nullptr;
    toy::Actor* mPlayerCamera = nullptr;
};

} // namespace onitaiji
