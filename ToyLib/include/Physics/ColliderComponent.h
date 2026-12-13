#pragma once

#include "Engine/Core/Component.h"
#include "Physics/ColliderFlags.h"
#include "Asset/Geometry/Polygon.h"
#include "Physics/PhysWorld.h"

#include <vector>
#include <memory>

namespace toy {

//-------------------------------------------------------------
// TargetingState
//------------------------------------------------------------------------------
// ・ゲーム中のSearch/Sensor機能からの通知状態を受け取る
//-------------------------------------------------------------
enum class TargetState
{
    None,       // 候補外
    Candidate,  // 候補（薄いマーク）
    Locked      // ロック中（強調マーク）
};

//------------------------------------------------------------------------------
// ColliderComponent
//------------------------------------------------------------------------------
// ・Actor にアタッチされる「当たり判定」用コンポーネント。
// ・生成時に自動で BoundingVolumeComponent を追加し、PhysWorld へ登録する。
// ・mFlags によって「自分が何者か」をビットフラグで保持する。
// ・PhysWorld 側から Collided() が呼ばれ、フレーム中に衝突した相手リストを保持する。
//------------------------------------------------------------------------------
class ColliderComponent : public Component
{
public:
    ColliderComponent(class Actor* a);
    virtual ~ColliderComponent();
    
    //--------------------------------------------------------------------------
    // 自分のコライダーフラグの操作
    //--------------------------------------------------------------------------
    // フラグ操作
    //--------------------------------------------------------------------------
    void SetFlags(uint32_t flags)          { mFlags = flags; UpdateDebugColor(); }
    void AddFlag(uint32_t flag)            { mFlags |= flag; UpdateDebugColor(); }
    void RemoveFlag(uint32_t flag)         { mFlags &= ~flag; UpdateDebugColor(); }

    // 単一フラグ判定（C_PLAYER_TEAM など）
    bool HasFlag(uint32_t flag) const
    {
        return (mFlags & flag) != 0;
    }

    // 複数のうち「どれか1つ」
    bool HasAnyFlag(uint32_t mask) const
    {
        return (mFlags & mask) != 0;
    }

    // 複数すべて含む（TEAM | HURTBOX 等）
    bool HasAllFlags(uint32_t mask) const
    {
        return (mFlags & mask) == mask;
    }

    uint32_t GetFlags() const { return mFlags; }

    // 攻撃コライダー(C_HITBOX)が与えるダメージ量。フラグと同様、意味づけは
    // Game Logic側（衝突相手の TakeDamage 呼び出し側）が行う。
    void SetDamage(int damage) { mDamage = damage; }
    int  GetDamage() const     { return mDamage; }

    //--------------------------------------------------------------------------
    // 衝突情報
    //--------------------------------------------------------------------------
    // PhysWorld から「このコライダーと当たったよ」と通知される。
    // ・同一相手は重複登録しない。
    // ・mIsCollided フラグも立てる。
    void Collided(ColliderComponent* c);
    
    // 当フレーム中に衝突した相手一覧（PhysWorld が埋める）
    const std::vector<ColliderComponent*>& GetTargetColliders() const { return mTargetColliders; }
    
    // 衝突バッファをクリア（毎フレーム PhysWorld 側から呼ぶ想定）
    void ClearCollidBuffer() { mTargetColliders.clear(); }
    
    void Update(float deltaTime) override;
    
    // 自前の BoundingVolume を取得
    class BoundingVolumeComponent* GetBoundingVolume() const { return mBoundingVolume; }
    
    // 現在衝突状態かどうか（少なくとも1つ以上当たっているか）
    bool GetCollided() const { return mIsCollided; }
    void SetCollided(bool b) { mIsCollided = b; }
    
    // 有効/無効
    bool GetEnabled() const { return mEnabled; }
    void SetEnabled(bool b) { mEnabled = b; }
    
    // レイを取得（レイコライダー用に派生クラスで override する）
    virtual Ray GetRay() const { return Ray(); }
    
    void SetIsTrigger(bool b) { mIsTrigger = b; }
    bool IsTrigger() const    { return mIsTrigger; }
    
    void SetTargetState(TargetState s) { mTargetState = s; }
    TargetState GetTargetState() const { return mTargetState; }
    
    Vector3 GetCenterPosition() const;

private:
    // 攻撃判定はデバッグ表示で見分けられるように色を変える。
    void UpdateDebugColor();

    // 少なくとも 1 つ以上のコライダーと当たっているか
    bool mIsCollided    { false };
    
    // 判定を行うかどうかのフラグ
    bool mEnabled       { true };
    
    // 自動で生成されたバウンディングボリューム
    class BoundingVolumeComponent* mBoundingVolume { nullptr };
    
    // 自分のコライダー種別（ビットフラグ）
    uint32_t mFlags     { C_NONE };

    // 攻撃コライダーが与えるダメージ量（C_HITBOX以外では未使用）
    int mDamage         { 0 };
    
    // このフレーム中に衝突した相手の一覧
    std::vector<ColliderComponent*> mTargetColliders;
    
    // Trigger当たっても反応しない
    bool mIsTrigger     { false };
    
    // ターゲッティング状態
    TargetState mTargetState { TargetState::None };
};

} // namespace toy
