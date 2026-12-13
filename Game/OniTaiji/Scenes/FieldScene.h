#pragma once

#include "FieldSceneBase.h"

namespace onitaiji {

class FieldScene : public FieldSceneBase
{
public:
    std::unique_ptr<toy::kit::IScene> CreateEditorReload() const override { return std::make_unique<FieldScene>(); }
    void Update(float deltaTime) override;
    std::vector<toy::kit::PauseMenuItem> GetPauseMenuItems() override;

protected:
    void DefineEnvironment() override;
    void DefineWorld() override;
    void DefineUI() override;

private:
    toy::TextSpriteComponent* mTextComp = nullptr;
    toy::ConfirmDialogActor* mConfirm = nullptr;
};

} // namespace onitaiji
