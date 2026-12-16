#pragma once

#include "../Difficulty.h"
#include "../Actors/OnitaijiPlayer.h"
#include "KitCore/SceneDesc.h"
#include "KitScenario/ScenarioPlayer.h"

namespace toy::kit { class DialogueShot; }

namespace onitaiji {

// 各フィールドでプレイヤーの生成・入力と難易度設定を共有する。
class FieldSceneBase : public toy::kit::IScene
{
public:
    void ProcessInput(const toy::InputState& input) override;

protected:
    using ObjectPlacer = void (FieldSceneBase::*)(const toy::kit::ScenePlacement&);
    using IScene::RegisterStaticObject;
    void RegisterStaticObject(const std::string& type, ObjectPlacer place)
    {
        IScene::RegisterStaticObject(type, [this, place](const auto& item) { (this->*place)(item); });
    }
    toy::TextSpriteComponent* CreateHudText(const std::string& id, const toy::UIRect& fallback, toy::kit::HudBindings::Visible visible = {});
    toy::TextSpriteComponent* CreateClock();
    void RegisterMaster(const std::string& eventID);
    void DefineUI() override;
    void UpdatePaused(float deltaTime) override;
    void UnloadScene() override;
    void SpawnCharacters() override;
    void ConfigureEnemySpawner(toy::kit::SpawnerDesc& desc) override;

    std::unique_ptr<toy::kit::Agent<toy::kit::Character>> mPlayer;

    void PlaceTree(const toy::kit::ScenePlacement& item);

    void PlaceWater(const toy::kit::ScenePlacement& item);
    void PlaceMirror(const toy::kit::ScenePlacement& item);

    toy::TextSpriteComponent* mTextComp = nullptr;
    toy::ConfirmDialogActor* mConfirm = nullptr;

private:
    bool CanTalkToMaster() const;
    toy::kit::DialogueShot* mDialogueShot = nullptr;
    void PlayScenario(const std::string& eventID);
    toy::kit::ScenarioCatalog mScenarios;
    toy::kit::ScenarioPlayer mScenario;

    toy::kit::TargetHandle mMaster;
    toy::kit::EventTriggerComponent* mTalkTrigger = nullptr;
    toy::TextSpriteComponent* mTalkHint = nullptr;
    toy::MessageBoxActor* mDialogue = nullptr;
    std::optional<Difficulty> mDifficulty;
};

} // namespace onitaiji
