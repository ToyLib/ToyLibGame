#include "Wolf.h"

namespace testrpg {

namespace {

toy::kit::HumanoidDesc MakeWolfDesc()
{
    toy::kit::HumanoidDesc desc;

    desc.model         = "Enemy/wolf.gltf";
    desc.meshDrawOrder = 1000;
    desc.yawOffsetDeg  = 180.0f; // モデルの正面がローカル-Z向きで作られているため、+Z(GetForward)に揃える補正

    desc.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT
                        | toy::C_HURTBOX | toy::C_ENEMY_TEAM;

    desc.candidateTexture = "target_scope.png"; // ロック中は専用スプライト無し（元仕様）

    desc.ambientSound       = "growling.wav";
    desc.ambientSoundVolume = 0.2f;

    desc.speechText     = "Bow \nwow !";
    desc.speechFontPath = "rounded-mplus-1c-bold.ttf";
    desc.speechColor    = Vector3(1.0f, 0.0f, 0.0f);

    // 視界に Player が入ったら ChaseBehavior が追跡を始める
    desc.enableVision     = true;
    desc.visionFovDeg     = 100.0f;
    desc.visionMaxDist    = 30.0f;
    desc.visionTargetMask = toy::C_PLAYER_TEAM;

    return desc;
}

toy::kit::ChaseBehaviorDesc MakeWolfChaseDesc()
{
    toy::kit::ChaseBehaviorDesc desc;
    desc.loseDistance = 30.0f;
    desc.moveSpeed   = 8.0f;
    desc.stopRange   = 4.0f;

    desc.idleAnim  = 2; // ANIM_IDLE（wolf.gltf のクリップ順）
    desc.chaseAnim = 3; // ANIM_RUN
    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
std::unique_ptr<Wolf> MakeWolf(toy::Application* app, toy::kit::Prefab* target)
{
    auto behavior = std::make_unique<toy::kit::ChaseBehavior>(MakeWolfChaseDesc());
    behavior->SetTarget(target);

    auto wolf = std::make_unique<Wolf>(app, std::move(behavior), MakeWolfDesc());
    wolf->GetBody().SetScale(3.0f);
    return wolf;
}

} // namespace testrpg
