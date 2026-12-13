#pragma once

#include "../OniTaiji/Actors/CharacterFactory.h"

namespace studio {

// 1回のテストで使用する個体。ターゲットはAIが参照するので、最後に破棄する。
class BehaviorTest
{
public:
    BehaviorTest(toy::Application& app, const onitaiji::Character& character, Vector3 position);
    ~BehaviorTest();
    void Update(float dt);
    toy::kit::Prefab& Body() const;
    const char* StateName() const;
    void MoveTarget(Vector3 position);
    void DrawStatus();
    bool AttackActive() const { return mEnemy && mEnemy->GetBody().IsAttackColliderActive(); }
    const Vector3& TargetPosition() const { return mTarget->GetPosition(); }

private:
    std::unique_ptr<toy::kit::Humanoid> mTarget;
    std::unique_ptr<onitaiji::Skirmisher> mEnemy;
    std::unique_ptr<onitaiji::NPC> mNPC;
    int mHits = 0;
    int mDamage = 1;
};

} // namespace studio
