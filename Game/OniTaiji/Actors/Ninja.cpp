#include "Ninja.h"
#include "SkirmisherBehaviorPresets.h"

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

    // 既定の OnSight では、このセンサーがプレイヤーを検知すると待機から追跡に移る。
    desc.enableVision     = true;
    desc.visionFovDeg     = 60.0f;
    desc.visionMaxDist    = 15.0f;
    desc.visionTargetMask = toy::C_BODY; // プレイヤー本体だけを見る（弾は対象外）

    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
// MakeNinja — Factory 関数
//  Ninja 用の本体 Desc と、指定された行動の Desc を MakeSkirmisher() に渡す。
//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                       NinjaBehaviorType behaviorType)
{
    if (behaviorType == NinjaBehaviorType::ChaseAttack)
    {
        auto body = MakeNinjaDesc();
        EnableSkirmisherPunch(body);
        // roaming を省くので、戦闘終了後はその場で待機する。
        // 発見距離（15m）より戦闘終了距離を長く取り、相手が少し離れても追跡を続ける。
        SkirmisherBehaviorDesc behavior;
        behavior.combat.trigger = CombatTrigger::OnSight;
        behavior.combat.disengageDistance = 37.5f;
        return MakeSkirmisher(app, position, target, body, behavior);
    }
    if (behaviorType == NinjaBehaviorType::Chase)
    {
        return MakeSkirmisher(app, position, target, MakeNinjaDesc(), MakeSkirmisherChaseDesc());
    }
    SkirmisherBehaviorDesc behavior;
    behavior.roaming = MakeSkirmisherFleeDesc();
    return MakeSkirmisher(app, position, target, MakeNinjaDesc(), behavior);
}

} // namespace onitaiji
