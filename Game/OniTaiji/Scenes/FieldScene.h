#pragma once

#include "ToyKit.h"
#include "ToyLib.h"
#include "../Actors/Noriko.h"
#include "../Actors/Skirmisher.h"

#include <memory>
#include <vector>

namespace onitaiji {

class FieldScene : public toy::kit::IScene
{
public:
    explicit FieldScene();

    // OnitaijiPlayer/FieldMonster は前方宣言のみのため、それらの std::unique_ptr を
    // 完全型が見える FieldScene.cpp 側で暗黙生成させる（out-of-line destructor）
    ~FieldScene() override;

    void ProcessInput(const struct toy::InputState& input) override;
    void Update(float deltaTime) override;

    // ポーズメニューに出す、このシーンだけの項目
    std::vector<toy::kit::PauseMenuItem> GetPauseMenuItems() override;
protected:
    // IScene の4フェーズ（Environment / World / SpawnCharacters / UI）
    void DefineEnvironment() override;
    void DefineWorld() override;
    void SpawnCharacters() override;
    void DefineUI() override;
private:

    void InitField();
    void DeployBricks();
    void PlaceCampfire(const Vector3& position);
    
    class toy::TextSpriteComponent* mTextComp;
    class toy::ConfirmDialogActor*  mConfirm = nullptr;

    // Prefab を内包する Game Logic 側オブジェクト（toy::Actor は継承しないため、
    // Scene 側で寿命を管理する）
    std::unique_ptr<class OnitaijiPlayer> mPlayer;
    std::vector<std::unique_ptr<Noriko>> mMonsters;
    std::vector<toy::kit::Spawner<Skirmisher>> mSpawners;
    toy::kit::SpawnGroup<Skirmisher> mEnemies{{
        .spawnFadeSec = 0.5f, .despawnDelaySec = 0.5f, .despawnFadeSec = 1.5f
    }};

    // メッシュ+コライダーだけの静止物（設計方針の StaticObject Prefab）
    std::vector<std::unique_ptr<toy::kit::StaticObject>> mStaticObjects;
};

} // namespace onitaiji
