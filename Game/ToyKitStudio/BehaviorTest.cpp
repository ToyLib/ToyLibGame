#include "BehaviorTest.h"
#include "../OniTaiji/Actors/CombatBehavior.h"
#include "KitBehavior/FleeBehavior.h"
#include "KitBehavior/MovementUtil.h"
#include <imgui.h>
#include <algorithm>

namespace studio {

BehaviorTest::BehaviorTest(toy::Application& app, const onitaiji::Character& c, Vector3 position)
{
    // プレイヤーと同じ体格とチームで索敵・接触判定を受ける。操作やカメラはStudioが担当する。
    toy::kit::HumanoidDesc desc;
    desc.model = "Hero/hero_f.gltf";
    desc.scale = 0.1f;
    desc.yawOffsetDeg = 180;
    desc.colliderScale = Vector3(.5f, 1, .4f);
    desc.colliderFlags = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;
    desc.enableGroundPose = false;
    desc.maxHp = 100;
    mTarget = std::make_unique<toy::kit::Humanoid>(&app, desc);
    mTarget->PlayAnimation(16);
    MoveTarget(position);

    if (c.npc)
        mNPC = onitaiji::CreateNPC(c, &app, Vector3::Zero, mTarget.get());
    else
    {
        mEnemy = onitaiji::CreateEnemy(c, &app, Vector3::Zero, mTarget.get());
        mEnemy->GetBody().OnAttackHit().Connect([this](const toy::kit::AttackHitEvent& e) {
            if (e.damage > 0) ++mHits;
        });
    }
    Body().SetPositionBoundsXZ(Vector3(-48, 0, -48), Vector3(48, 0, 48));
}

BehaviorTest::~BehaviorTest()
{
    // Actor はフレーム末尾で回収されるため、再開始直後の判定から先に除外する。
    mTarget->SetCollisionEnabled(false);
    Body().SetCollisionEnabled(false);
    if (mEnemy) mEnemy->GetBody().SetAttackColliderActive(false);
}

toy::kit::Prefab& BehaviorTest::Body() const
{
    if (mNPC) return mNPC->GetBody();
    return mEnemy->GetBody();
}

void BehaviorTest::MoveTarget(Vector3 position)
{
    mTarget->SetPosition(Vector3(std::clamp(position.x, -48.f, 48.f), 0,
                                std::clamp(position.z, -48.f, 48.f)));
}

void BehaviorTest::Update(float dt)
{
    toy::kit::FaceTowardPointXZ(*mTarget, Body().GetPosition());
    if (mNPC) mNPC->Update(dt);
    else
    {
        // EnemyPopulation と同様に、攻撃・被弾・ノックバック中は意思決定を止める。
        auto& body = mEnemy->GetBody();
        if (body.IsMovable() && !body.IsPlayingAnimationOnce()) mEnemy->Update(dt);
    }
}

const char* BehaviorTest::StateName() const
{
    if (mNPC)
    {
        using Flee = toy::kit::FleeBehavior;
        const auto* ai = dynamic_cast<const Flee*>(mNPC->GetBehavior());
        if (!ai) return "Idle";
        switch (ai->GetState())
        {
            case Flee::State::Idle: return "Idle";
            case Flee::State::Flee: return "Flee";
            case Flee::State::Observe: return "Observe";
        }
        return "Unknown";
    }
    const auto& body = mEnemy->GetBody();
    if (body.IsDefeated()) return "Defeated";
    using State = onitaiji::SkirmisherState;
    const auto* ai = dynamic_cast<const onitaiji::CombatBehavior*>(mEnemy->GetBehavior());
    if (!ai) return "Idle";
    if (body.IsPlayingAnimationOnce() && !AttackActive()) return "Hit reaction";
    switch (ai->GetState())
    {
        case State::Idle: return "Idle";
        case State::Wander: return "Wander";
        case State::Return: return "Return";
        case State::Alert: return "Alert";
        case State::Flee: return "Flee";
        case State::Observe: return "Observe";
        case State::Chase: return "Chase";
        case State::Attack: return "Attack";
        case State::Retreat: return "Retreat";
        case State::CombatObserve: return "Combat watch";
        case State::Strafe: return "Strafe";
    }
    return "Unknown";
}

void BehaviorTest::DrawStatus()
{
    ImGui::SeparatorText("Live behavior");
    ImGui::Text("State   %s", StateName());
    ImGui::Text("Sensor   %s    Distance   %.2f", Body().HasSensorHit() ? "Detected" : "Clear",
                toy::kit::GetDistanceXZ(Body(), TargetPosition()));
    if (!mEnemy) return;
    auto& body = mEnemy->GetBody();
    ImGui::Text("Enemy HP   %d / %d", body.GetHp(), body.GetMaxHp());
    ImGui::Text("Target HP   %d / %d    Hits   %d", mTarget->GetHp(), mTarget->GetMaxHp(), mHits);
    ImGui::Text("Attack collider   %s", AttackActive() ? "Active" : "Off");
    ImGui::BeginDisabled(body.IsDefeated());
    ImGui::SliderInt("Damage", &mDamage, 1, body.GetMaxHp(), "%d", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::Button("Damage enemy")) body.TakeDamage(mDamage);
    ImGui::EndDisabled();
    if (body.IsDefeated() || mTarget->IsDefeated())
        ImGui::TextWrapped("Restart to restore both characters.");
}

} // namespace studio
