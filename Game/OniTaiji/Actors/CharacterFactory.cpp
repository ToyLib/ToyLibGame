#include "CharacterFactory.h"
#include "SkirmisherBehaviorPresets.h"
#include "KitBehavior/FleeBehavior.h"
#include "KitBehavior/MakeAgent.h"

namespace onitaiji {
namespace {
Vector3 XYZ(const std::array<float, 3>& v)
{
    return Vector3(v[0], v[1], v[2]);
}

void ApplyBody(const Character& c, auto& body)
{
    body.model = c.model;
    body.displayName = c.name;
    body.scale = c.scale;
    body.yawOffsetDeg = c.yaw;
    body.colliderOffset = XYZ(c.body.offset);
    body.colliderScale = XYZ(c.body.scale);
    body.enableVision = true;
    body.visionTargetMask = toy::C_BODY;
    body.visionFovDeg = c.fov;
    body.visionMaxDist = c.sight;
}
} // namespace

std::unique_ptr<Skirmisher> CreateEnemy(const Character& c, toy::Application* app,
                                        const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = MakeSkirmisherBody(c.model.c_str(), c.name.c_str());
    ApplyBody(c, body);
    body.maxHp = c.hp;
    const auto& b = c.behavior;
    if (c.CanAttack())
    {
        EnableSkirmisherPunch(body);
        body.attackColliderOffset = XYZ(c.attack.offset);
        body.attackColliderScale = XYZ(c.attack.scale);
        body.attackDamage = c.damage;
    }

    SkirmisherBehaviorDesc ai;
    ai.combat.motions = c.motions;
    if (b.routine == Routine::Flee) ai.roaming = b.flee;
    if (b.routine != Routine::Idle) ai.wanderRadius = b.wander;
    ai.combat.trigger = b.trigger;
    ai.combat.disengageDistance = b.disengage;
    ai.combat.personality = b.personality;

    if (c.model == "Monsters/Big/Bunny.gltf")
    {
        body.toonRender = true;
        body.contourFactor = 1.001f;
    }
    else if (c.model == "Monsters/Big/Dino.gltf" || c.model == "Monsters/Big/Orc.gltf")
        body.nameYOffset = 4.2f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

std::unique_ptr<NPC> CreateNPC(const Character& c, toy::Application* app,
                              const Vector3& pos, toy::kit::Prefab* target)
{
    toy::kit::CreatureDesc body;
    ApplyBody(c, body);
    body.fontPath = "Font/rounded-mplus-1c-bold.ttf";
    body.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT;
    body.cancelRootTranslationBone = "Hip";
    body.nameYOffset = 3.0f;
    std::unique_ptr<toy::kit::FleeBehavior> behavior;
    if (c.behavior.routine == Routine::Flee)
    {
        auto ai = c.behavior.flee;
        ai.idleAnim = c.motions.idle;
        ai.fleeAnim = c.motions.flee;
        behavior = std::make_unique<toy::kit::FleeBehavior>(ai);
        behavior->SetTarget(target);
    }
    auto npc = toy::kit::MakeAgent(app, body, std::move(behavior), pos);
    npc->GetBody().PlayAnimation(c.motions.idle);
    return npc;
}
} // namespace onitaiji
