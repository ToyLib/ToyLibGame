#pragma once

#include "EnemyPopulation.h"
#include "../Actors/Noriko.h"
#include "../Actors/OnitaijiPlayer.h"
#include "KitCore/SceneDesc.h"

namespace onitaiji {

// 地形・天候・UI は各シーンが設定し、配置とキャラクターの管理は共通化する。
class FieldSceneBase : public toy::kit::IScene
{
public:
    const toy::kit::SceneDesc* GetSceneDesc() const override { return &mSceneDesc; }
    void ProcessInput(const toy::InputState& input) override;

protected:
    void LoadLayout(const std::string& sceneFile);
    void SpawnCharacters() override;
    void UpdateCharacters(float deltaTime);

    // NPC と敵が参照するため、Player は最後に破棄する。
    std::unique_ptr<OnitaijiPlayer> mPlayer;

private:
    void PlaceObject(const toy::kit::ScenePlacement& item);
    void PlaceCampfire(const toy::kit::ScenePlacement& item);

    toy::kit::SceneDesc mSceneDesc;
    std::vector<std::unique_ptr<Noriko>> mNPCs;
    EnemyPopulation mEnemies;
    std::vector<std::unique_ptr<toy::kit::StaticObject>> mStaticObjects;
};

} // namespace onitaiji
