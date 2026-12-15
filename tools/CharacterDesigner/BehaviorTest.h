#pragma once

#include "KitCharacter/CharacterFactory.h"

namespace character_designer {

// 1回のテストで使用する個体。ターゲットはAIが参照するので、最後に破棄する。
class BehaviorTest
{
public:
    BehaviorTest(toy::Application& app, const toy::kit::character::CharacterData& character,
                 Vector3 position,
                 const toy::kit::character::CharacterData& target);
    ~BehaviorTest();
    void Update(float dt);
    toy::kit::Prefab& Body() const;
    const char* StateName() const;
    void MoveTarget(Vector3 position);
    void DrawStatus();
    void PlaceEnemy();
    void RemoveEnemy();
    bool AttackActive() const { return mFighter && mFighter->GetBody().IsAttackColliderActive(); }
    const Vector3& TargetPosition() const { return mTarget->GetPosition(); }

private:
    std::unique_ptr<toy::kit::Character> mTarget;
    std::unique_ptr<toy::kit::Character> mDummy;
    std::unique_ptr<toy::kit::Agent<toy::kit::Character>> mFighter;
    std::unique_ptr<toy::kit::IAgent> mNPC;
    int mHits = 0;
    int mDamage = 1;
};

} // namespace character_designer
