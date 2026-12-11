#pragma once

#include "ToyKit.h"
#include "ToyLib.h"
#include "../Actors/Noriko.h"

#include <memory>
#include <vector>

namespace onitaiji {

class SnowScene : public toy::kit::IScene
{
public:
    explicit SnowScene();

    // OnitaijiPlayer/FieldMonster は前方宣言のみのため、それらの std::unique_ptr を
    // 完全型が見える SnowScene.cpp 側で暗黙生成させる（out-of-line destructor）
    ~SnowScene() override;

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
    void DeployGround();
    void DeploySky();
    void DeployFire(Vector3 pos);
    std::unique_ptr<class toy::WeatherManager> mWeather;

    class toy::TextSpriteComponent* mTextComp;
    class toy::ConfirmDialogActor*  mConfirm = nullptr;

    toy::Actor* mPlayerCamera;

    // Prefab を内包する Game Logic 側オブジェクト（toy::Actor は継承しないため、
    // Scene 側で寿命を管理する）
    std::unique_ptr<class OnitaijiPlayer> mPlayer;
    std::vector<std::unique_ptr<Noriko>> mMonsters;


};

} // namespace onitaiji
