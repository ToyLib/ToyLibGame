#include "Bunny.h"
#include "SkirmisherBehaviorPresets.h"

namespace onitaiji {

namespace {

//=============================================================================
// Desc（構築レシピ）を作る
//  Monsters/Big/Bunny.gltf のクリップ順は Ninja.gltf と同じ（同アセットパック）:
//  0 Death, 1 Duck, 2 HitReact, 3 Idle, 4 Jump, 5 Jump_Idle, 6 Jump_Land,
//  7 No, 8 Punch, 9 Run, 10 Walk, 11 Wave, 12 Weapon, 13 Yes
//=============================================================================
toy::kit::HumanoidDesc MakeBunnyDesc()
{
    toy::kit::HumanoidDesc desc;
    desc.model        = "Monsters/Big/Bunny.gltf";
    desc.scale        = 1.0f;
    desc.yawOffsetDeg = 180.0f; // モデルの正面がローカル-Z向きで作られているため、+Z(GetForward)に揃える補正

    desc.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT
                        | toy::C_HURTBOX | toy::C_ENEMY_TEAM;

    desc.maxHp = 30; // 動作確認用の仮値

    desc.displayName = "ウサギ団";
    desc.fontPath    = "Font/rounded-mplus-1c-bold.ttf";
    desc.nameYOffset = 4.0f;
    
    desc.candidateTexture = "UI/candidate.png";
    desc.lockedTexture    = "UI/lockon.png";

    desc.enableVision     = true;
    desc.visionFovDeg     = 60.0f;
    desc.visionMaxDist    = 15.0f;
    desc.visionTargetMask = toy::C_BODY; // プレイヤー本体だけを見る（弾は対象外）

    desc.toonRender = true;
    desc.contourFactor = 1.001f;

    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                       BunnyBehaviorType behaviorType)
{
    if (behaviorType == BunnyBehaviorType::Chase)
    {
        return MakeSkirmisher(app, position, target, MakeBunnyDesc(), MakeSkirmisherChaseDesc());
    }
    auto body = MakeBunnyDesc();
    EnableSkirmisherPunch(body);

    // 目で捉えたときは逃走か警戒を選び、HP が減った個体だけが反撃に移る。
    // 戦闘中の間合いや離脱確率は Ninja と共通の既定値。30m 離れると出現位置へ帰る。
    SkirmisherBehaviorDesc behavior;
    behavior.roaming = MakeSkirmisherFleeDesc();
    behavior.combat.trigger = CombatTrigger::OnDamage;
    behavior.combat.disengageDistance = 30.0f;
    return MakeSkirmisher(app, position, target, body, behavior);
}

} // namespace onitaiji
