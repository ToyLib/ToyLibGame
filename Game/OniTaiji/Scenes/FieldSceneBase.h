#pragma once

#include "../Difficulty.h"
#include "../Actors/OnitaijiPlayer.h"
#include "KitCore/SceneDesc.h"
#include "KitScenario/DialogueController.h"

namespace onitaiji {

// 各フィールドでプレイヤーの生成・入力と難易度設定を共有する。
class FieldSceneBase : public toy::kit::IScene
{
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
    void SpawnCharacters() override;
    void ConfigureEnemySpawner(toy::kit::SpawnerDesc& desc) override;

    toy::kit::Character* mPlayer = nullptr; // SetPlayer でシーンに登録した本体

    void PlaceTree(const toy::kit::ScenePlacement& item);

    void PlaceWater(const toy::kit::ScenePlacement& item);
    void PlaceMirror(const toy::kit::ScenePlacement& item);

    toy::TextSpriteComponent* mTextComp = nullptr;
    toy::ConfirmDialogActor* mConfirm = nullptr;

private:
    void PlayScenario(const std::string& eventID, toy::kit::TargetHandle master);

    toy::kit::DialogueController* mDialogue = nullptr;
    PlayerControlBehavior* mControls = nullptr; // プレイヤーの Agent が所有
    std::optional<Difficulty> mDifficulty;
};

} // namespace onitaiji
