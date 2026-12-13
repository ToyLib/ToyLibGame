#pragma once

#include "KitPrefab/HumanoidDesc.h"
#include "KitBehavior/ChaseBehaviorDesc.h"
#include "KitBehavior/FleeBehaviorDesc.h"

namespace onitaiji {

// Monsters/Big の4種で共通の向き・判定・索敵・表示。攻撃判定は戦闘する個体だけに追加する。
inline toy::kit::HumanoidDesc MakeSkirmisherBody(const char* model, const char* name)
{
    toy::kit::HumanoidDesc body;
    body.model = model;
    body.scale = 1.0f;
    body.yawOffsetDeg = 180.0f;
    body.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT | toy::C_HURTBOX | toy::C_ENEMY_TEAM;
    body.displayName = name;
    body.fontPath = "Font/rounded-mplus-1c-bold.ttf";
    body.nameYOffset = 4.0f;
    body.candidateTexture = "UI/candidate.png";
    body.lockedTexture = "UI/lockon.png";
    body.enableVision = true;
    body.visionFovDeg = 60.0f;
    body.visionMaxDist = 15.0f;
    body.visionTargetMask = toy::C_BODY;
    return body;
}

inline void EnableSkirmisherPunch(toy::kit::HumanoidDesc& body)
{
    body.enableAttackCollider = true;
    body.attackColliderOffset = Vector3(0.0f, 0.0f, 1.0f);
    body.attackColliderScale = Vector3(0.6f, 1.0f, 0.6f);
    body.attackDamage = 10;
}

// Monsters/Big の4種は Idle が 3、Run が 9。
inline toy::kit::FleeBehaviorDesc MakeSkirmisherFleeDesc()
{
    toy::kit::FleeBehaviorDesc desc;
    desc.loseDistance = 30.0f;
    desc.moveSpeed    = 6.0f;
    desc.stopRange    = 4.0f;
    desc.idleAnim     = 3;
    desc.fleeDurationMax = 2.5f;
    desc.fleeAnim     = 9;
    return desc;
}

inline toy::kit::ChaseBehaviorDesc MakeSkirmisherChaseDesc()
{
    toy::kit::ChaseBehaviorDesc desc;
    desc.loseDistance = 25.0f;
    desc.moveSpeed    = 8.0f;
    desc.stopRange    = 4.0f;
    desc.idleAnim     = 3;
    desc.chaseAnim    = 9;
    return desc;
}

} // namespace onitaiji
