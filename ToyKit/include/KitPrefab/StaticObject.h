#pragma once

#include "KitPrefab/Prefab.h"
#include "KitPrefab/StaticObjectDesc.h"
#include "ToyLib.h"

namespace toy::kit {

//=============================================================================
// StaticObject
//  建物や家具などの配置物。メッシュとコライダーを持ち、必要に応じて重力を適用する。
//  表示と当たり判定は個別に切り替えられる。
//=============================================================================
class StaticObject : public Prefab
{
public:
    StaticObject(toy::Application* app, const StaticObjectDesc& desc);
    ~StaticObject() override = default;

    //-------------------------------------------------------------------
    // 表示と衝突判定の切り替え
    //-------------------------------------------------------------------
    // 非表示にして通り抜けられるようにする場合は、SetCollisionEnabled(false) も呼ぶ。
    void SetVisible(bool visible) override;
    void SetCollisionEnabled(bool enabled) override;

    // アニメーションを持たないため何もしない
    void PlayAnimation(int /*clipIndex*/, toy::AnimFlags /*flags*/ = toy::AnimFlags::None) override {}
    void PlayAnimationBlend(int /*clipIndex*/, float /*blendDuration*/,
                            toy::AnimFlags /*flags*/ = toy::AnimFlags::None) override {}

private:
    friend class EffectActor;

    toy::MeshComponent*     mMesh     { nullptr };
    toy::ColliderComponent* mCollider { nullptr };
};

} // namespace toy::kit
