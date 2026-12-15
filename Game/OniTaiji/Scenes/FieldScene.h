#pragma once

#include "KitScenario/ScenarioPlayer.h"

#include "FieldSceneBase.h"

namespace onitaiji {

class FieldScene : public FieldSceneBase
{
public:
    const char* GetSceneID() const override { return "Field"; }
    void ProcessInput(const toy::InputState& input) override;
    void Update(float deltaTime) override;
    std::vector<toy::kit::PauseMenuItem> GetPauseMenuItems() override;

protected:
    void DefineWorld() override;
    void OnLayoutLoaded() override;
    void DefineUI() override;

private:
    bool CanTalkToMaster() const;
    void PlayScenario(const std::string& eventID);
    toy::kit::ScenarioCatalog mScenarios;
    toy::kit::ScenarioPlayer mScenario;

    toy::kit::TargetHandle mMaster;
    toy::kit::EventTriggerComponent* mTalkTrigger = nullptr;
    bool mHintVisible = false;
    toy::TextSpriteComponent* mTalkHint = nullptr;
    toy::MessageBoxActor* mDialogue = nullptr;
    toy::TextSpriteComponent* mTextComp = nullptr;
    toy::ConfirmDialogActor* mConfirm = nullptr;
};

} // namespace onitaiji
