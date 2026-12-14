#pragma once

#include "KitCharacter/CharacterFactory.h"

namespace character_designer {

// 1回のテストで使用する個体。ターゲットはAIが参照するので、最後に破棄する。
class BehaviorTest
{
public:
    // behavior は試したい動き方。戦闘の数値がないキャラクターは routine だけを使う。
    BehaviorTest(toy::Application& app, const toy::kit::character::Character& character,
                 const toy::kit::character::EnemyBehavior& behavior, Vector3 position,
                 const toy::kit::character::Character& target);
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
    std::unique_ptr<toy::kit::character::Skirmisher> mEnemy;
    std::unique_ptr<toy::kit::character::NPC> mNPC;
    int mHits = 0;
    int mDamage = 1;
};

} // namespace character_designer
