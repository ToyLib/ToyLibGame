#pragma once

#include "KitCore/IScene.h"
#include "KitCutscene/DialogueShot.h"
#include "KitScenario/ScenarioPlayer.h"

namespace onitaiji {

class PrologueScene final : public toy::kit::IScene
{
public:
    const char* GetSceneID() const override { return "Prologue"; }
    bool AllowsPause() const override { return false; }

protected:
    void DefineWorld() override;
    void DefineUI() override;
    void Update(float dt) override;
    void UnloadScene() override;

private:
    void RegisterCast(const std::string& id, toy::kit::TargetHandle& handle);

    toy::kit::TargetHandle mHero, mMaster;
    toy::kit::DialogueShot* mShot = nullptr;
    toy::MessageBoxActor* mBox = nullptr;
    toy::kit::ScenarioPlayer mScenario;
    float mIntroSeconds = .8f;
};

} // namespace onitaiji
