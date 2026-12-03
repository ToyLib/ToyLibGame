#include "Ninja.h"

namespace onitaiji {

namespace {

//=============================================================================
// Desc（構築レシピ）を作る
//  Monsters/Big/Ninja.gltf のクリップ順: 0 Death, 1 Duck, 2 HitReact, 3 Idle,
//  4 Jump, 5 Jump_Idle, 6 Jump_Land, 7 No, 8 Punch, 9 Run, 10 Walk, 11 Wave,
//  12 Weapon, 13 Yes
//=============================================================================
toy::kit::HumanoidDesc MakeNinjaDesc()
{
    toy::kit::HumanoidDesc desc;
    desc.model        = "Monsters/Big/Ninja.gltf";
    desc.scale        = 1.0f;
    desc.yawOffsetDeg = 180.0f; // モデルの正面がローカル-Z向きで作られているため、+Z(GetForward)に揃える補正

    desc.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT
                        | toy::C_HURTBOX | toy::C_ENEMY_TEAM;

    desc.maxHp = 30; // 動作確認用の仮値

    desc.displayName = "忍者";
    desc.fontPath    = "Font/rounded-mplus-1c-bold.ttf";
    desc.nameYOffset = 4.0f;
    
    desc.candidateTexture = "UI/candidate.png";
    desc.lockedTexture    = "UI/lockon.png";

    // 視界に OnitaijiPlayer が入ったら選択された Behavior（Flee/Chase）が動き出す
    desc.enableVision     = true;
    desc.visionFovDeg     = 60.0f;
    desc.visionMaxDist    = 15.0f;
    desc.visionTargetMask = toy::C_PLAYER_TEAM;

    return desc;
}

// Noriko と同じ FleeBehavior（見つかったら逃げる）用パラメータ
toy::kit::FleeBehaviorDesc MakeNinjaFleeDesc()
{
    toy::kit::FleeBehaviorDesc desc;
    desc.loseDistance = 30.0f; // visionMaxDist より少し大きめにしてヒステリシスを持たせる
    desc.moveSpeed    = 6.0f;
    desc.idleAnim     = 3;  // Idle
    desc.fleeAnim     = 9;  // Run
    return desc;
}

// Wolf/Shiro と同じ ChaseBehavior（見つかったら追いかける）用パラメータ
toy::kit::ChaseBehaviorDesc MakeNinjaChaseDesc()
{
    toy::kit::ChaseBehaviorDesc desc;
    desc.loseDistance = 25.0f;
    desc.moveSpeed   = 8.0f;
    desc.stopRange   = 4.0f;
    desc.idleAnim    = 3; // Idle
    desc.chaseAnim   = 9; // Run
    return desc;
}

// ChaseAttackBehavior（見つかったら追いかけ、近づいたら攻撃してくる）用パラメータ
ChaseAttackBehaviorDesc MakeNinjaChaseAttackDesc()
{
    ChaseAttackBehaviorDesc desc;
    desc.loseDistance = 25.0f;
    desc.moveSpeed    = 8.0f;
    desc.attackRange  = 4.0f; // ChaseBehaviorのstopRange(4.0f)と同じ値。物理コライダーで近づける実測距離に合わせる
    desc.idleAnim     = 3; // Idle
    desc.chaseAnim    = 9; // Run
    desc.attackAnim   = 8; // Punch
    return desc;
}

// 攻撃する版のNinjaだけ、本体Descに攻撃コライダーを追加したものを使う
toy::kit::HumanoidDesc MakeNinjaChaseAttackBodyDesc()
{
    toy::kit::HumanoidDesc desc = MakeNinjaDesc();
    desc.enableAttackCollider = true;
    desc.attackColliderOffset = Vector3(0.0f, 0.0f, 1.0f);
    desc.attackColliderScale  = Vector3(0.6f, 1.0f, 0.6f);
    desc.attackDamage         = 10;
    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
// MakeNinja — Factory 関数
//  behaviorType で Noriko の FleeBehavior と Wolf/Shiro の ChaseBehavior の
//  どちらを使うかを選ぶ。中身は Ninja用の Desc を組み立てて MakeSkirmisher()
//  に渡すだけ（Skirmisher 自体は Ninja のことを一切知らない）。
//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                       NinjaBehaviorType behaviorType)
{
    if (behaviorType == NinjaBehaviorType::ChaseAttack)
    {
        return MakeSkirmisher(app, position, target, MakeNinjaChaseAttackBodyDesc(), MakeNinjaChaseAttackDesc());
    }
    if (behaviorType == NinjaBehaviorType::Chase)
    {
        return MakeSkirmisher(app, position, target, MakeNinjaDesc(), MakeNinjaChaseDesc());
    }
    return MakeSkirmisher(app, position, target, MakeNinjaDesc(), MakeNinjaFleeDesc());
}

} // namespace onitaiji
