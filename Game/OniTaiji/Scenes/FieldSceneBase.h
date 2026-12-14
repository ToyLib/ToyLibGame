#pragma once

#include "EnemyPopulation.h"
#include "KitCharacter/NPC.h"
#include "KitCharacter/Companion.h"
#include "../Actors/OnitaijiPlayer.h"
#include "KitCore/SceneDesc.h"

namespace onitaiji {

// 地形・天候・UI は各シーンが設定し、配置とキャラクターの管理は共通化する。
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
    void RegisterCharactersFromAssets();
    void RegisterNPC(const std::string& type, toy::kit::character::NPCFactory create);
    void RegisterEnemy(const std::string& type, EnemyPopulation::Factory create);
    void SpawnCharacters() override;
    void UpdateCharacters(float deltaTime);

    // NPC と敵が参照するため、Player は最後に破棄する。
    std::unique_ptr<toy::kit::character::Player> mPlayer;

    void PlaceBrick(const toy::kit::ScenePlacement& item);
    void PlaceTree(const toy::kit::ScenePlacement& item);
    void PlaceWaterEffect(const toy::kit::ScenePlacement& item);
    void PlaceWater(const toy::kit::ScenePlacement& item);
    void PlaceMirror(const toy::kit::ScenePlacement& item);
    void PlaceCampfire(const toy::kit::ScenePlacement& item);

private:
    void PlaceCharacter(toy::kit::Prefab& body, const toy::kit::ScenePlacement& item);
    std::vector<std::unique_ptr<toy::kit::character::NPC>> mNPCs;
    std::vector<std::unique_ptr<toy::kit::character::Companion>> mCompanions;
    EnemyPopulation mEnemies;
    std::vector<std::unique_ptr<toy::kit::StaticObject>> mStaticObjects;
};

} // namespace onitaiji
