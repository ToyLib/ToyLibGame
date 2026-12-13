#include "FieldNPCs.h"
#include "KitBehavior/FleeBehavior.h"
#include "KitBehavior/MakeAgent.h"

namespace onitaiji {
namespace {

toy::kit::CreatureDesc MakeNPCBody(const char* model, const char* name)
{
    toy::kit::CreatureDesc body;
    body.model = model;
    body.displayName = name;
    body.fontPath = "Font/rounded-mplus-1c-bold.ttf";
    // 非戦闘 NPC は地形と衝突するが、ロックオンや攻撃の対象には含めない。
    body.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT;
    return body;
}

std::unique_ptr<NPC> MakeFleeingNPC(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target,
                                    const toy::kit::CreatureDesc& body, const toy::kit::FleeBehaviorDesc& ai)
{
    auto behavior = std::make_unique<toy::kit::FleeBehavior>(ai);
    behavior->SetTarget(target);
    return toy::kit::MakeAgent(app, body, std::move(behavior), pos);
}

} // namespace

std::unique_ptr<NPC> MakeNoriko(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = MakeNPCBody("Field/noriko.glb", "海苔子");
    body.scale = 3.0f;
    body.yawOffsetDeg = 180.0f; // モデルの正面（-Z）を GetForward() の +Z に揃える。
    body.cancelRootTranslationBone = "Hip";
    body.colliderScale = Vector3(0.7f, 1.0f, 0.7f);
    body.nameYOffset = 3.0f;
    body.enableVision = true;
    body.visionFovDeg = 60.0f;
    body.visionMaxDist = 10.0f;
    body.visionTargetMask = toy::C_BODY;

    // Player を見つけたら逃げ、途中で立ち止まって距離を確認する。
    toy::kit::FleeBehaviorDesc ai;
    ai.loseDistance = 22.0f;
    ai.moveSpeed = 4.0f;
    ai.idleAnim = 0;
    ai.fleeAnim = 1;
    ai.fleeDurationMax = 2.5f;
    return MakeFleeingNPC(app, pos, target, body, ai);
}

} // namespace onitaiji
